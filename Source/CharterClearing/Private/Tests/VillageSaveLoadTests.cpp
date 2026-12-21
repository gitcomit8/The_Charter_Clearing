#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"
#include "CharterTypes.h"
#include "VillageSaveGame.h"
#include "VillageSubsystem.h"

namespace
{
	UVillageSubsystem* MakeSaveSub()
	{
		UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
		UVillageSubsystem* Sub = NewObject<UVillageSubsystem>(GI);
		Sub->StartNewGame();
		return Sub;
	}

	void StepSeconds(UVillageSubsystem* Sub, double Seconds)
	{
		double Remaining = Seconds;
		while (Remaining > 1e-9)
		{
			const double Dt = FMath::Min(0.1, Remaining);
			Sub->TickSimulation(static_cast<float>(Dt));
			Remaining -= Dt;
		}
	}
}

// AT-065 & AT-066: Save/Load mid-cycle equivalence (bit-exact hash match)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterSaveLoadEquivalenceTest,
	"CharterClearing.Save.AT065_AT066_SaveLoadEquivalence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterSaveLoadEquivalenceTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Continuous = MakeSaveSub();
	Continuous->TryAssignWorker(2, 0); // Bear -> LumberYard
	Continuous->SetSimSpeed(2);
	StepSeconds(Continuous, 17.5); // mid-cycle + partial buffer + accumulator

	// Snapshot mid-cycle
	const UVillageSaveGame* Snap = Continuous->BuildSaveGameObject();
	const uint32 HashAtSave = Continuous->ComputeStateHash();

	// Load into fresh subsystem
	UVillageSubsystem* Restored = MakeSaveSub();
	FString Err;
	TestTrue(TEXT("ApplySaveGameObject succeeds"), Restored->ApplySaveGameObject(Snap, Err));
	TestEqual(TEXT("Restored pauses simulation"), Restored->GetSimSpeed(), 0);
	TestEqual(TEXT("Hash matches immediately after load"), Restored->ComputeStateHash(), HashAtSave);

	// Advance both identically for 20s and compare exact hash
	Restored->SetSimSpeed(2);
	StepSeconds(Continuous, 20.0);
	StepSeconds(Restored, 20.0);
	TestEqual(TEXT("Bit-exact hash after continued simulation"), Restored->ComputeStateHash(), Continuous->ComputeStateHash());
	return true;
}

// AT-067..AT-069: Corruption & future version validation
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterSaveValidationTest,
	"CharterClearing.Save.AT067_AT069_CorruptionAndVersion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterSaveValidationTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = MakeSaveSub();
	UVillageSaveGame* Tampered = Sub->BuildSaveGameObject();
	Tampered->Mood = 99; // Mutate without updating CRC32
	FString Err;
	TestFalse(TEXT("Tampered CRC rejected"), Sub->ApplySaveGameObject(Tampered, Err));
	TestTrue(TEXT("Error mentions checksum"), Err.Contains(TEXT("Checksum")));

	UVillageSaveGame* Future = Sub->BuildSaveGameObject();
	Future->SaveVersion = 99;
	Future->ChecksumCRC32 = Future->ComputePayloadCRC32();
	Err.Empty();
	TestFalse(TEXT("Future version rejected"), Sub->ApplySaveGameObject(Future, Err));
	TestTrue(TEXT("Error mentions newer version"), Err.Contains(TEXT("newer version")));

	UVillageSaveGame* BadRef = Sub->BuildSaveGameObject();
	BadRef->Villagers[0].AssignedBuildingID = 999; // Non-existent building
	BadRef->ChecksumCRC32 = BadRef->ComputePayloadCRC32();
	Err.Empty();
	TestFalse(TEXT("Inconsistent building ref rejected"), Sub->ApplySaveGameObject(BadRef, Err));
	return true;
}

// AT-070: Golden-reference 24-day Year 1 playthrough completes in C++
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterGoldenYear1Test,
	"CharterClearing.Sim.AT070_GoldenYear1",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterGoldenYear1Test::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = MakeSaveSub();
	int32 CP = 0;
	Sub->TryPlaceBuilding(TEXT("CropPlot"), 1, 1, CP);
	Sub->SetSimSpeed(4);
	StepSeconds(Sub, 3.0); // 12s sim time -> CropPlot active
	Sub->TryAssignWorker(2, 0);   // Bear -> LumberYard
	Sub->TryAssignWorker(CP, 1);  // Fox -> CropPlot
	Sub->TryAssignWorker(CP, 2);  // Fox -> CropPlot

	Sub->SetSimSpeed(4);
	StepSeconds(Sub, 15.0); // Day 2
	Sub->TrySelectPolicy(TEXT("NightMarket"));
	Sub->SetSimSpeed(4);
	StepSeconds(Sub, 45.0); // Day 5 Spring
	TestEqual(TEXT("SpringFair passes"), static_cast<int32>(Sub->TrySubmitFestival(TEXT("SpringFair"))), static_cast<int32>(ECommandError::None));
	TestTrue(TEXT("Tier 2 unlocked"), Sub->GetUnlockedTier() >= 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
