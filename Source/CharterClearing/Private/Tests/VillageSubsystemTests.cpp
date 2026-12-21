#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"
#include "CharterTypes.h"
#include "VillageSubsystem.h"

namespace
{
	UVillageSubsystem* CreateFreshSubsystem()
	{
		UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
		UVillageSubsystem* Sub = NewObject<UVillageSubsystem>(GI);
		Sub->StartNewGame();
		return Sub;
	}

	void AdvanceSeconds(UVillageSubsystem* Sub, double TotalSeconds, double StepSeconds)
	{
		double Remaining = TotalSeconds;
		while (Remaining > 1e-9)
		{
			const double Dt = FMath::Min(StepSeconds, Remaining);
			Sub->TickSimulation(static_cast<float>(Dt));
			Remaining -= Dt;
		}
	}
}

// AT-001: New game starts paused with exact resources, 4 villagers, 2 buildings
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterInitStateTest,
	"CharterClearing.Init.AT001_NewGameState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterInitStateTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = CreateFreshSubsystem();
	TestEqual(TEXT("SimSpeed starts paused"), Sub->GetSimSpeed(), 0);
	TestEqual(TEXT("Year"), Sub->GetYear(), 1);
	TestEqual(TEXT("Season Spring"), static_cast<int32>(Sub->GetSeason()), static_cast<int32>(ESeason::Spring));
	TestEqual(TEXT("SeasonDay"), Sub->GetSeasonDay(), 1);
	TestEqual(TEXT("Wood"), Sub->GetResource(EResourceType::Wood), 40);
	TestEqual(TEXT("Berries"), Sub->GetResource(EResourceType::Berries), 12);
	TestEqual(TEXT("Food"), Sub->GetResource(EResourceType::Food), 16);
	TestEqual(TEXT("Coins"), Sub->GetResource(EResourceType::Coins), 25);
	TestEqual(TEXT("Mood"), Sub->GetMood(), 70);
	TestEqual(TEXT("Population"), Sub->GetPopulation(), 4);
	TestEqual(TEXT("PopCap"), Sub->GetPopCap(), 4);
	TestEqual(TEXT("Starting buildings"), Sub->GetBuildings().Num(), 2);
	TestEqual(TEXT("TUT_01 queued"), static_cast<int32>(Sub->PeekModalQueue()), static_cast<int32>(EModalEvent::TutorialIntro));
	return true;
}

// AT-002 & AT-003 & AT-005: Polar ring counts, radii, clearance, and transform
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterPolarGridTest,
	"CharterClearing.World.AT002_AT005_PolarGrid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterPolarGridTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Ring 1 slots"), CharterPolar::GetRingSlotCount(1), 8);
	TestEqual(TEXT("Ring 2 slots"), CharterPolar::GetRingSlotCount(2), 12);
	TestEqual(TEXT("Ring 3 slots"), CharterPolar::GetRingSlotCount(3), 16);
	TestEqual(TEXT("Ring 1 radius"), CharterPolar::GetRingRadiusCm(1), 760);
	TestEqual(TEXT("Ring 2 radius"), CharterPolar::GetRingRadiusCm(2), 1400);
	TestEqual(TEXT("Ring 3 radius"), CharterPolar::GetRingRadiusCm(3), 2050);

	// Ring 1 chord = 2 * R * sin(pi / 8) minus footprint 400cm >= 181cm
	const double Chord1 = 2.0 * 760.0 * FMath::Sin(PI / 8.0);
	TestTrue(TEXT("Ring 1 clearance >= 181cm"), (Chord1 - CharterPolar::FootprintDiameterCm) >= 181.0);

	// Sector 0 faces inward (-X from +R,0,0 -> Yaw 180)
	const FTransform T0 = CharterPolar::GetSlotWorldTransform(1, 0);
	TestTrue(TEXT("Sector 0 X == 760"), FMath::IsNearlyEqual(T0.GetLocation().X, 760.0, 0.01));
	TestTrue(TEXT("Sector 0 Y == 0"), FMath::IsNearlyEqual(T0.GetLocation().Y, 0.0, 0.01));
	TestTrue(TEXT("Sector 0 Yaw == 180"), FMath::IsNearlyEqual(T0.Rotator().Yaw, 180.0, 0.01));
	return true;
}

// AT-006: CharterTree (ID 0) cannot be demolished
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterTreeProtectedTest,
	"CharterClearing.World.AT006_CharterTreeProtected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterTreeProtectedTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = CreateFreshSubsystem();
	TestEqual(TEXT("Cannot demolish CharterTree"), static_cast<int32>(Sub->TryDemolishBuilding(0)), static_cast<int32>(ECommandError::InvalidTarget));
	TestEqual(TEXT("Building count unchanged"), Sub->GetBuildings().Num(), 2);
	return true;
}

// AT-009, AT-010, AT-011, AT-012, AT-013: Determinism across speeds and frame rates
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterClockDeterminismTest,
	"CharterClearing.Sim.AT009_AT016_ClockDeterminism",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterClockDeterminismTest::RunTest(const FString& Parameters)
{
	// AT-009: 0x freezes clock
	UVillageSubsystem* Paused = CreateFreshSubsystem();
	AdvanceSeconds(Paused, 10.0f, 0.05f);
	TestEqual(TEXT("Paused DayTimeMs == 0"), Paused->GetDayTimeMs(), 0);

	// AT-010: 1x (60s), 2x (30s), 4x (15s) all advance exactly 1 day (60,000 ms)
	UVillageSubsystem* S1 = CreateFreshSubsystem();
	UVillageSubsystem* S2 = CreateFreshSubsystem();
	UVillageSubsystem* S4 = CreateFreshSubsystem();
	S1->SetSimSpeed(1);
	S2->SetSimSpeed(2);
	S4->SetSimSpeed(4);

	AdvanceSeconds(S1, 60.0f, 0.05f);
	AdvanceSeconds(S2, 30.0f, 0.05f);
	AdvanceSeconds(S4, 15.0f, 0.05f);

	TestEqual(TEXT("1x Day 2"), S1->GetSeasonDay(), 2);
	TestEqual(TEXT("2x Day 2"), S2->GetSeasonDay(), 2);
	TestEqual(TEXT("4x Day 2"), S4->GetSeasonDay(), 2);
	TestEqual(TEXT("1x vs 2x DayTimeMs"), S1->GetDayTimeMs(), S2->GetDayTimeMs());
	TestEqual(TEXT("1x vs 4x DayTimeMs"), S1->GetDayTimeMs(), S4->GetDayTimeMs());

	// AT-012: Delta > 0.25s clamped
	UVillageSubsystem* ClampSub = CreateFreshSubsystem();
	ClampSub->SetSimSpeed(1);
	ClampSub->TickSimulation(5.0f);
	TestEqual(TEXT("Clamped to 250ms -> 2 ticks (200ms)"), ClampSub->GetDayTimeMs(), 200);
	TestEqual(TEXT("Remainder 50ms in accumulator"), ClampSub->GetAccumulatorMs(), 50);

	// AT-016: Season rollover after Day 6 pauses and unlocks Tier 2
	UVillageSubsystem* SeasonSub = CreateFreshSubsystem();
	SeasonSub->SetSimSpeed(4);
	// 6 days * 60s / 4x = 90 real seconds
	AdvanceSeconds(SeasonSub, 90.0f, 0.1f);
	TestEqual(TEXT("Advanced to Summer"), static_cast<int32>(SeasonSub->GetSeason()), static_cast<int32>(ESeason::Summer));
	TestEqual(TEXT("SeasonDay reset to 1"), SeasonSub->GetSeasonDay(), 1);
	TestEqual(TEXT("UnlockedTier == 2"), SeasonSub->GetUnlockedTier(), 2);
	TestEqual(TEXT("Paused on season rollover"), SeasonSub->GetSimSpeed(), 0);
	return true;
}

// AT-017 to AT-026: Construction, atomic failure, cancel, upgrade, Tier 4 discount, demolish
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterConstructionTest,
	"CharterClearing.World.AT017_AT026_ConstructionLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterConstructionTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = CreateFreshSubsystem();

	// AT-018: Locked ring fails atomically
	int32 BadID = -1;
	TestEqual(TEXT("Ring 2 locked"), static_cast<int32>(Sub->TryPlaceBuilding(TEXT("CropPlot"), 2, 0, BadID)), static_cast<int32>(ECommandError::RingLocked));
	TestEqual(TEXT("Wood unchanged"), Sub->GetResource(EResourceType::Wood), 40);

	// AT-019: Occupied slot fails atomically (Burrow is at Ring 1, Sector 0)
	TestEqual(TEXT("Slot occupied"), static_cast<int32>(Sub->TryPlaceBuilding(TEXT("CropPlot"), 1, 0, BadID)), static_cast<int32>(ECommandError::SlotOccupied));
	TestEqual(TEXT("Wood unchanged"), Sub->GetResource(EResourceType::Wood), 40);

	// AT-017: Valid paused placement completes at 10,000ms
	int32 CropID = 0;
	TestEqual(TEXT("Place CropPlot"), static_cast<int32>(Sub->TryPlaceBuilding(TEXT("CropPlot"), 1, 1, CropID)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Wood deducted"), Sub->GetResource(EResourceType::Wood), 30);

	FBuildingState State;
	TestTrue(TEXT("Found CropPlot"), Sub->GetBuildingByID(CropID, State));
	TestEqual(TEXT("Constructing"), static_cast<int32>(State.State), static_cast<int32>(EBuildingState::Constructing));

	Sub->SetSimSpeed(1);
	AdvanceSeconds(Sub, 10.0f, 0.1f);
	Sub->GetBuildingByID(CropID, State);
	TestEqual(TEXT("Active after 10s"), static_cast<int32>(State.State), static_cast<int32>(EBuildingState::Active));

	// AT-021: Cancel construction refunds 100%
	int32 CancelID = 0;
	Sub->TryPlaceBuilding(TEXT("Burrow"), 1, 3, CancelID);
	TestEqual(TEXT("Wood after Burrow"), Sub->GetResource(EResourceType::Wood), 15);
	TestEqual(TEXT("Cancel OK"), static_cast<int32>(Sub->TryCancelConstruction(CancelID)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Wood refunded 100%"), Sub->GetResource(EResourceType::Wood), 30);

	// AT-022: Upgrade CropPlot Lv1 -> Lv2 completes in 12s
	TestEqual(TEXT("Upgrade OK"), static_cast<int32>(Sub->TryUpgradeBuilding(CropID)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Wood after upgrade"), Sub->GetResource(EResourceType::Wood), 15);
	TestEqual(TEXT("Coins after upgrade"), Sub->GetResource(EResourceType::Coins), 5);
	AdvanceSeconds(Sub, 12.0f, 0.1f);
	Sub->GetBuildingByID(CropID, State);
	TestEqual(TEXT("CropPlot Lv2 Active"), State.Level, 2);

	// AT-023: Tier 4 applies -20% upgrade discount
	Sub->UnlockTier(4);
	int32 UpWood = 0, UpCoins = 0;
	Sub->GetUpgradeCosts(2, UpWood, UpCoins); // LumberYard base 20W / 25C -> 16W / 20C
	TestEqual(TEXT("Tier 4 upgrade wood 16"), UpWood, 16);
	TestEqual(TEXT("Tier 4 upgrade coins 20"), UpCoins, 20);

	// AT-024: Demolish refunds 50% Wood & AT-026 Burrow keeps villagers
	TestEqual(TEXT("Demolish Burrow ID 1"), static_cast<int32>(Sub->TryDemolishBuilding(1)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Refund 7 Wood (floor(15/2))"), Sub->GetResource(EResourceType::Wood), 22);
	TestEqual(TEXT("Population preserved"), Sub->GetPopulation(), 4);
	TestEqual(TEXT("PopCap dropped to 2"), Sub->GetPopCap(), 2);

	// AT-025: Demolish while upgrading refunds 50% base Wood + 100% upgrade cost
	Sub->TryAddResource(EResourceType::Coins, 20); // Now 25 Coins
	TestEqual(TEXT("Start LumberYard upgrade"), static_cast<int32>(Sub->TryUpgradeBuilding(2)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Demolish upgrading LumberYard"), static_cast<int32>(Sub->TryDemolishBuilding(2)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Refund 6 base + 16 upgrade wood"), Sub->GetResource(EResourceType::Wood), 28);
	TestEqual(TEXT("Refund 20 upgrade coins"), Sub->GetResource(EResourceType::Coins), 25);
	return true;
}

// Market trades (atomic, works while paused)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterMarketTradeTest,
	"CharterClearing.Economy.MarketTrades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterMarketTradeTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = CreateFreshSubsystem();
	TestEqual(TEXT("BuyWood while paused"), static_cast<int32>(Sub->TryMarketTrade(TEXT("BuyWood"))), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Coins 25->10"), Sub->GetResource(EResourceType::Coins), 10);
	TestEqual(TEXT("Wood 40->50"), Sub->GetResource(EResourceType::Wood), 50);

	// Second BuyWood fails atomically (only 10 Coins)
	TestEqual(TEXT("BuyWood fails"), static_cast<int32>(Sub->TryMarketTrade(TEXT("BuyWood"))), static_cast<int32>(ECommandError::InsufficientResources));
	TestEqual(TEXT("Coins unchanged"), Sub->GetResource(EResourceType::Coins), 10);
	TestEqual(TEXT("Wood unchanged"), Sub->GetResource(EResourceType::Wood), 50);

	// SellBerries works (12 -> 2 Berries, +6 Coins)
	TestEqual(TEXT("SellBerries OK"), static_cast<int32>(Sub->TryMarketTrade(TEXT("SellBerries"))), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Berries 12->2"), Sub->GetResource(EResourceType::Berries), 2);
	TestEqual(TEXT("Coins 10->16"), Sub->GetResource(EResourceType::Coins), 16);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
