#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"
#include "CharterTypes.h"
#include "VillageSubsystem.h"

namespace
{
	UVillageSubsystem* MakeGameplaySub()
	{
		UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
		UVillageSubsystem* Sub = NewObject<UVillageSubsystem>(GI);
		Sub->StartNewGame();
		return Sub;
	}

	void TickSimSeconds(UVillageSubsystem* Sub, double Seconds, double Step = 0.1)
	{
		double Remaining = Seconds;
		while (Remaining > 1e-9)
		{
			const double Dt = FMath::Min(Step, Remaining);
			Sub->TickSimulation(static_cast<float>(Dt));
			Remaining -= Dt;
		}
	}
}

// AT-027..AT-032: Worker assignment, reassignment reset, Bear/Fox/Owl bonuses, milli-unit buffer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterWorkforceAndYieldTest,
	"CharterClearing.Workforce.AT027_AT032_WorkersAndYields",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterWorkforceAndYieldTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = MakeGameplaySub();

	// Assign Bear #0 to LumberYard ID 2
	TestEqual(TEXT("Assign Bear #0"), static_cast<int32>(Sub->TryAssignWorker(2, 0)), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("TUT_02 queued after first assign"),
		static_cast<int32>(Sub->PopModalQueue()), static_cast<int32>(EModalEvent::TutorialIntro));
	TestEqual(TEXT("TUT_02 second"),
		static_cast<int32>(Sub->PopModalQueue()), static_cast<int32>(EModalEvent::TutorialControls));

	// Add second Bear via extra food + days? Better: verify 1 Bear yields 2,600 milli-Wood per 10s cycle (2 + 0.6)
	Sub->SetSimSpeed(1);
	TickSimSeconds(Sub, 10.0); // 1 cycle -> 2600 milli = 2 Wood + 600 buffer
	TestEqual(TEXT("1 Bear 1 cycle: 40->42 Wood"), Sub->GetResource(EResourceType::Wood), 42);
	FBuildingState B;
	Sub->GetBuildingByID(2, B);
	TestEqual(TEXT("Buffer 600 milli"), B.OutputBufferMilli, 600);

	// 5 more cycles = 6 total (1 min) -> 6 * 2600 = 15,600 milli = 15 Wood + 600 buffer
	TickSimSeconds(Sub, 40.0); // 50s total (stay before day rollover upkeep)
	Sub->GetBuildingByID(2, B);
	TestEqual(TEXT("1 Bear 5 cycles: 40+13=53 Wood"), Sub->GetResource(EResourceType::Wood), 53);
	TestEqual(TEXT("Buffer 0 milli after 5 cycles"), B.OutputBufferMilli, 0);

	// AT-029: Reassigning resets CycleProgressMs
	TickSimSeconds(Sub, 5.0);
	FVillagerState V0;
	Sub->GetVillagerByID(0, V0);
	TestEqual(TEXT("Mid-cycle progress 5000ms"), V0.CycleProgressMs, 5000);
	int32 CropID = 0;
	Sub->TryPlaceBuilding(TEXT("CropPlot"), 1, 1, CropID);
	TickSimSeconds(Sub, 10.0); // finish CropPlot build (Wood also ticked +1 cycle)
	TestEqual(TEXT("Reassign Bear to CropPlot"), static_cast<int32>(Sub->TryAssignWorker(CropID, 0)), static_cast<int32>(ECommandError::None));
	Sub->GetVillagerByID(0, V0);
	TestEqual(TEXT("CycleProgressMs reset on reassign"), V0.CycleProgressMs, 0);

	// AT-028: Unassign clears link
	TestEqual(TEXT("Unassign Bear"), static_cast<int32>(Sub->TryUnassignWorker(0)), static_cast<int32>(ECommandError::None));
	Sub->GetVillagerByID(0, V0);
	TestEqual(TEXT("Unassigned building -1"), V0.AssignedBuildingID, -1);

	// AT-031: Fox (+25%) at CropPlot -> 2,500 milli/cycle -> 2 cycles = 5 Berries
	UVillageSubsystem* FoxSub = MakeGameplaySub();
	int32 CP = 0;
	FoxSub->TryPlaceBuilding(TEXT("CropPlot"), 1, 1, CP);
	FoxSub->SetSimSpeed(1);
	TickSimSeconds(FoxSub, 10.0);
	FoxSub->TryAssignWorker(CP, 1); // Fox
	TickSimSeconds(FoxSub, 20.0);
	TestEqual(TEXT("Fox 2 cycles -> 12+5=17 Berries"), FoxSub->GetResource(EResourceType::Berries), 17);
	return true;
}

// AT-033..AT-037: Kitchen, Workshop, FestivalStall modes, WaitingForInput, StorageFull
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterRecipesAndOverflowTest,
	"CharterClearing.Economy.AT033_AT037_RecipesAndOverflow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterRecipesAndOverflowTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = MakeGameplaySub();
	Sub->UnlockTier(3);
	Sub->TryAddResource(EResourceType::Coins, 200);
	Sub->TryAddResource(EResourceType::Wood, 200);
	Sub->TryAddResource(EResourceType::Melons, 30); // Higher than Berries (12) -> AnyCrop picks Melons

	int32 KitchenID = 0, WorkshopID = 0, StallID = 0;
	Sub->TryPlaceBuilding(TEXT("Kitchen"), 2, 0, KitchenID);
	Sub->TryPlaceBuilding(TEXT("Workshop"), 3, 0, WorkshopID);
	Sub->TryPlaceBuilding(TEXT("FestivalStall"), 3, 1, StallID);
	Sub->SetSimSpeed(1);
	TickSimSeconds(Sub, 10.0); // finish all builds

	// AT-033: Kitchen consumes 2 Melons (highest crop) -> 3 Food (+25% Owl -> 3750 milli)
	Sub->TryAssignWorker(KitchenID, 3); // Owl
	const int32 FoodBefore = Sub->GetResource(EResourceType::Food);
	TickSimSeconds(Sub, 10.0);
	TestEqual(TEXT("Kitchen chose Melons (30->28)"), Sub->GetResource(EResourceType::Melons), 28);
	TestEqual(TEXT("Owl Kitchen 1 cycle +3 Food"), Sub->GetResource(EResourceType::Food), FoodBefore + 3);

	// AT-034: Workshop consumes 1 Wood + 1 Melon -> 2 Crafts (+30% Bear -> 2600 milli)
	Sub->TryUnassignWorker(3);
	Sub->TryAssignWorker(WorkshopID, 0); // Bear
	const int32 WoodBefore = Sub->GetResource(EResourceType::Wood);
	TickSimSeconds(Sub, 10.0);
	TestEqual(TEXT("Workshop consumed 1 Wood"), Sub->GetResource(EResourceType::Wood), WoodBefore - 1);
	TestEqual(TEXT("Workshop consumed 1 Melon"), Sub->GetResource(EResourceType::Melons), 27);
	TestEqual(TEXT("Workshop produced 2 Crafts"), Sub->GetResource(EResourceType::Crafts), 2);

	// AT-035: FestivalStall Auto picks SellCrafts (1 Craft -> 12 Coins)
	Sub->TryUnassignWorker(0);
	Sub->TryAssignWorker(StallID, 1); // Fox (+25% -> 15 Coins)
	const int32 CoinsBefore = Sub->GetResource(EResourceType::Coins);
	TickSimSeconds(Sub, 10.0);
	TestEqual(TEXT("Stall sold 1 Craft"), Sub->GetResource(EResourceType::Crafts), 1);
	TestEqual(TEXT("Fox Stall +15 Coins"), Sub->GetResource(EResourceType::Coins), CoinsBefore + 15);

	// AT-036: WaitingForInput holds at CycleMs without losing progress
	Sub->TryUnassignWorker(1);
	Sub->TrySetRecipeMode(StallID, ERecipeMode::SellCrafts);
	Sub->TrySpendResource(EResourceType::Crafts, Sub->GetResource(EResourceType::Crafts));
	Sub->TryAssignWorker(StallID, 1);
	TickSimSeconds(Sub, 12.0);
	FBuildingState StallState;
	Sub->GetBuildingByID(StallID, StallState);
	TestEqual(TEXT("Stall WaitingForInput"), static_cast<int32>(StallState.StatusBadge), static_cast<int32>(EBuildingBadge::WaitingForInput));
	FVillagerState V1;
	Sub->GetVillagerByID(1, V1);
	TestEqual(TEXT("Held at 10,000ms"), V1.CycleProgressMs, 10000);

	// AT-037: StorageFull pauses LumberYard without advancing
	Sub->TryUnassignWorker(1);
	Sub->TryAddResource(EResourceType::Wood, 999);
	Sub->TryAssignWorker(2, 0);
	TickSimSeconds(Sub, 10.0);
	FBuildingState LumberState;
	Sub->GetBuildingByID(2, LumberState);
	TestEqual(TEXT("LumberYard StorageFull"), static_cast<int32>(LumberState.StatusBadge), static_cast<int32>(EBuildingBadge::StorageFull));
	return true;
}

// AT-039..AT-048: Upkeep, MasterGuild tax, starvation, mood drift, Crunch lockout, recruitment
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterUpkeepMoodTest,
	"CharterClearing.Sim.AT039_AT048_UpkeepMoodRecruitment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterUpkeepMoodTest::RunTest(const FString& Parameters)
{
	// AT-039 & AT-040: Food consumed first, then raw crop fallback
	UVillageSubsystem* Sub = MakeGameplaySub();
	Sub->TrySpendResource(EResourceType::Food, 14); // 2 Food left, 12 Berries left, 4 villagers
	Sub->SetSimSpeed(1);
	TickSimSeconds(Sub, 60.0); // Day 1 rollover
	TestEqual(TEXT("Food drained to 0"), Sub->GetResource(EResourceType::Food), 0);
	TestEqual(TEXT("2 Berries consumed"), Sub->GetResource(EResourceType::Berries), 10);
	TestEqual(TEXT("Mood unchanged (no starvation)"), Sub->GetMood(), 70);

	// AT-041 & AT-042: Starvation sets hungry & -10 Mood once/day
	Sub->TrySpendResource(EResourceType::Berries, 10); // 0 Food, 0 Crops
	TickSimSeconds(Sub, 60.0); // Day 2 rollover
	TestEqual(TEXT("Starvation -10 Mood"), Sub->GetMood(), 60);
	FVillagerState V0;
	Sub->GetVillagerByID(0, V0);
	TestTrue(TEXT("Villager marked hungry"), V0.bIsHungry);

	// Next day with Food clears hungry
	Sub->TryAddResource(EResourceType::Food, 10);
	TickSimSeconds(Sub, 60.0);
	Sub->GetVillagerByID(0, V0);
	TestFalse(TEXT("Hungry cleared when fed"), V0.bIsHungry);

	// AT-045: Mood < 20 disables Crunch & forces Normal
	Sub->SetMoodForTest(15);
	TestEqual(TEXT("Crunch rejected low mood"), static_cast<int32>(Sub->TrySetShift(2, EShiftState::Crunch)), static_cast<int32>(ECommandError::CrunchDisabledLowMood));

	// AT-048: Recruitment cycles Bear -> Fox -> Owl when Pop < PopCap, Food >= 10, Mood >= 30
	UVillageSubsystem* RecSub = MakeGameplaySub();
	int32 Burrow2 = 0;
	RecSub->TryPlaceBuilding(TEXT("Burrow"), 1, 1, Burrow2);
	RecSub->SetSimSpeed(1);
	TickSimSeconds(RecSub, 60.0); // finishes burrow (PopCap 6), day rollover recruits Bear #4
	TestEqual(TEXT("Recruited 5th villager"), RecSub->GetPopulation(), 5);
	FVillagerState V4;
	RecSub->GetVillagerByID(4, V4);
	TestEqual(TEXT("5th villager is Bear"), static_cast<int32>(V4.Species), static_cast<int32>(ESpecies::Bear));
	RecSub->TryAddResource(EResourceType::Food, 10); // Ensure Food >= 10 after 5 rations
	TickSimSeconds(RecSub, 60.0); // recruits Fox #5
	FVillagerState V5;
	RecSub->GetVillagerByID(5, V5);
	TestEqual(TEXT("6th villager is Fox"), static_cast<int32>(V5.Species), static_cast<int32>(ESpecies::Fox));
	return true;
}

// AT-049..AT-064: Policies, festivals, discounts, Victory, Endless Year 10 clamp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCharterPoliciesAndFestivalsTest,
	"CharterClearing.Progression.AT049_AT064_PoliciesFestivalsVictory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)
bool FCharterPoliciesAndFestivalsTest::RunTest(const FString& Parameters)
{
	UVillageSubsystem* Sub = MakeGameplaySub();

	// AT-049 & AT-052: ApprenticeShifts adds +1 slot ONLY on production buildings, not Burrow
	TestEqual(TEXT("Select ApprenticeShifts"), static_cast<int32>(Sub->TrySelectPolicy(TEXT("ApprenticeShifts"))), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Duplicate Tier 2 policy blocked"), static_cast<int32>(Sub->TrySelectPolicy(TEXT("MasterGuild"))), static_cast<int32>(ECommandError::PolicyAlreadyChosen));
	FBuildingState Burrow, Lumber;
	Sub->GetBuildingByID(1, Burrow);
	Sub->GetBuildingByID(2, Lumber);
	TestEqual(TEXT("Burrow stays 0 slots"), Sub->GetEffectiveMaxSlots(Burrow), 0);
	TestEqual(TEXT("LumberYard gains +1 slot (2->3)"), Sub->GetEffectiveMaxSlots(Lumber), 3);

	// AT-053 & AT-054: GrandFeast and SurplusReserve are mutually exclusive Tier 3 policies
	UVillageSubsystem* FestSub = MakeGameplaySub();
	TestEqual(TEXT("Select GrandFeast"), static_cast<int32>(FestSub->TrySelectPolicy(TEXT("GrandFeast"))), static_cast<int32>(ECommandError::None));
	TestEqual(TEXT("Duplicate Tier 3 SurplusReserve blocked"), static_cast<int32>(FestSub->TrySelectPolicy(TEXT("SurplusReserve"))), static_cast<int32>(ECommandError::PolicyAlreadyChosen));
	// Separate subsystem verifies SurplusReserve 50% crop refund
	{
		UVillageSubsystem* SurpSub = MakeGameplaySub();
		TestEqual(TEXT("Select SurplusReserve"), static_cast<int32>(SurpSub->TrySelectPolicy(TEXT("SurplusReserve"))), static_cast<int32>(ECommandError::None));
		SurpSub->TryAddResource(EResourceType::Berries, 100);
		SurpSub->TryAddResource(EResourceType::Wood, 100);
		SurpSub->SetSimSpeed(4);
		TickSimSeconds(SurpSub, 60.0);
		const int32 SurpBerriesBefore = SurpSub->GetResource(EResourceType::Berries);
		TestEqual(TEXT("SurplusReserve SpringFair OK"), static_cast<int32>(SurpSub->TrySubmitFestival(TEXT("SpringFair"))), static_cast<int32>(ECommandError::None));
		TestEqual(TEXT("SurplusReserve 50% crop refund"), SurpSub->GetResource(EResourceType::Berries), SurpBerriesBefore - 45 + 22);
	}
	// Window closed on Day 1
	TestEqual(TEXT("Day 1 festival closed"), static_cast<int32>(FestSub->TrySubmitFestival(TEXT("SpringFair"))), static_cast<int32>(ECommandError::FestivalWindowClosed));
	FestSub->TryAddResource(EResourceType::Berries, 100);
	FestSub->TryAddResource(EResourceType::Wood, 100);
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 60.0); // 4 * 60 = 240s = 4 days -> Day 5 Spring
	TestEqual(TEXT("Now Day 5"), FestSub->GetSeasonDay(), 5);
	const int32 CoinsBefore = FestSub->GetResource(EResourceType::Coins);
	TestEqual(TEXT("SpringFair submit OK"), static_cast<int32>(FestSub->TrySubmitFestival(TEXT("SpringFair"))), static_cast<int32>(ECommandError::None));
	// AT-053: GrandFeast 1.5x rewards (+60 Coins, +150 Prestige)
	TestEqual(TEXT("GrandFeast +60 Coins"), FestSub->GetResource(EResourceType::Coins), CoinsBefore + 60);
	TestEqual(TEXT("GrandFeast +150 Prestige"), FestSub->GetResource(EResourceType::Prestige), 150);
	// AT-056: Duplicate blocked
	TestEqual(TEXT("Duplicate festival blocked"), static_cast<int32>(FestSub->TrySubmitFestival(TEXT("SpringFair"))), static_cast<int32>(ECommandError::FestivalAlreadySubmitted));
	// AT-058: Early Tier 2 unlock never changes seasonal crop away from Berries
	TestEqual(TEXT("Tier 2 unlocked early"), FestSub->GetUnlockedTier(), 2);
	TestEqual(TEXT("Still Spring"), static_cast<int32>(FestSub->GetSeason()), static_cast<int32>(ESeason::Spring));

	// AT-060..AT-062: 3-festival discount & Victory -> Continue Endless
	// Advance to Summer Day 5
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 30.0); // Day 6 -> Summer Day 1 (pauses on rollover)
	FestSub->TryAddResource(EResourceType::Melons, 100);
	FestSub->TryAddResource(EResourceType::Food, 100);
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 60.0); // Summer Day 5
	FestSub->TrySubmitFestival(TEXT("SummerMarket"));
	// Autumn Day 5
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 30.0); // Autumn Day 1 (pauses)
	FestSub->TryAddResource(EResourceType::Pumpkins, 100);
	FestSub->TryAddResource(EResourceType::Crafts, 100);
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 60.0); // Autumn Day 5
	FestSub->TrySubmitFestival(TEXT("AutumnFeast"));
	// Check exact 45% discount: 38 RootVeg, 22 Crafts, 44 Wood, 88 Coins
	const FFestivalRequirements Reqs = FestSub->GetFestivalRequirements(TEXT("CharterRestoration"));
	TestEqual(TEXT("Discount 4500 bps"), Reqs.DiscountBps, 4500);
	TestEqual(TEXT("Req RootVeg 38"), Reqs.CropQty, 38);
	TestEqual(TEXT("Req Crafts 22"), Reqs.Crafts, 22);
	TestEqual(TEXT("Req Wood 44"), Reqs.Wood, 44);
	TestEqual(TEXT("Req Coins 88"), Reqs.Coins, 88);

	// Winter Day 5 -> Victory
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 30.0); // Winter Day 1 (pauses)
	FestSub->TryAddResource(EResourceType::RootVeg, 100);
	FestSub->TryAddResource(EResourceType::Wood, 100);
	FestSub->TryAddResource(EResourceType::Coins, 200);
	FestSub->SetSimSpeed(4);
	TickSimSeconds(FestSub, 60.0); // Winter Day 5
	TestEqual(TEXT("CharterRestoration OK"), static_cast<int32>(FestSub->TrySubmitFestival(TEXT("CharterRestoration"))), static_cast<int32>(ECommandError::None));
	TestTrue(TEXT("HasWonOnce true"), FestSub->HasWonOnce());
	TestEqual(TEXT("Paused on Victory"), FestSub->GetSimSpeed(), 0);

	// Continue Endless -> Year 2 Spring, 0 festivals completed
	FestSub->ContinueEndlessMode();
	TestEqual(TEXT("Year 2"), FestSub->GetYear(), 2);
	TestEqual(TEXT("Reset festivals completed"), FestSub->GetCurrentYearFestivalsCompleted(), 0);

	// AT-064: Year 10 scaled requirements clamped at 80% storage cap
	const FFestivalRequirements Y10 = FestSub->GetFestivalRequirements(TEXT("CharterRestoration"), 10);
	TestTrue(TEXT("Y10 Wood <= 80% cap"), Y10.Wood <= (FestSub->GetStorageCap(EResourceType::Wood) * 80) / 100);
	TestTrue(TEXT("Y10 RootVeg <= 80% cap"), Y10.CropQty <= (FestSub->GetStorageCap(EResourceType::RootVeg) * 80) / 100);
	TestTrue(TEXT("Y10 Crafts <= 80% cap"), Y10.Crafts <= (FestSub->GetStorageCap(EResourceType::Crafts) * 80) / 100);
	TestTrue(TEXT("Y10 Coins <= 80% cap"), Y10.Coins <= (FestSub->GetStorageCap(EResourceType::Coins) * 80) / 100);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
