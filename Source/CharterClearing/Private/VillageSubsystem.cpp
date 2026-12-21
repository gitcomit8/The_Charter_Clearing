#include "VillageSubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

void UVillageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadDefinitionFallbacks();
	LoadDataTablesFromAssets();
	StartNewGame();
	bIsInitialized = true;
}

void UVillageSubsystem::Deinitialize()
{
	bIsInitialized = false;
	Super::Deinitialize();
}

TStatId UVillageSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVillageSubsystem, STATGROUP_Tickables);
}

bool UVillageSubsystem::IsTickable() const
{
	if (!bIsInitialized || SimSpeed <= 0 || bHasBlockingModal)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	return World != nullptr && World->IsGameWorld();
}

void UVillageSubsystem::Tick(float DeltaTime)
{
	TickSimulation(DeltaTime);
}

void UVillageSubsystem::TickSimulation(float DeltaSeconds)
{
	if (SimSpeed <= 0 || bHasBlockingModal)
	{
		return;
	}

	// Clamp frame delta to [0, 250ms] and apply SimSpeed exactly once (round to absorb float32 ULP drift)
	const int32 DeltaMs = FMath::RoundToInt(FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0, 0.25) * 1000.0);
	AccumulatorMs += DeltaMs * SimSpeed;

	int32 Steps = 0;
	while (AccumulatorMs >= FixedTickMs && Steps < MaxCatchUpTicksPerFrame)
	{
		AccumulatorMs -= FixedTickMs;
		StepFixed100Ms();
		++Steps;
	}
}

void UVillageSubsystem::LoadDefinitionFallbacks()
{
	StorageCaps.Empty();
	StorageCaps.Add(EResourceType::Wood, 999);
	StorageCaps.Add(EResourceType::Berries, 500);
	StorageCaps.Add(EResourceType::Melons, 500);
	StorageCaps.Add(EResourceType::Pumpkins, 500);
	StorageCaps.Add(EResourceType::RootVeg, 500);
	StorageCaps.Add(EResourceType::Food, 999);
	StorageCaps.Add(EResourceType::Crafts, 999);
	StorageCaps.Add(EResourceType::Coins, 99999);
	StorageCaps.Add(EResourceType::Prestige, 999999);

	auto MakeBuilding = [](const TCHAR* Name, int32 Tier, int32 W, int32 C, int32 UpW, int32 UpC,
		int32 Slots1, int32 Slots2, int32 Pop1, int32 Pop2, FName Recipe) -> FBuildingRow
	{
		FBuildingRow Row;
		Row.DisplayName = FText::FromString(Name);
		Row.UnlockTier = Tier;
		Row.WoodCost = W;
		Row.CoinCost = C;
		Row.UpgradeWoodCost = UpW;
		Row.UpgradeCoinCost = UpC;
		Row.BuildDurationMs = ConstructionDurationMs;
		Row.UpgradeDurationMs = UpgradeDurationMs;
		Row.BaseSlotsLv1 = Slots1;
		Row.BaseSlotsLv2 = Slots2;
		Row.PopCapLv1 = Pop1;
		Row.PopCapLv2 = Pop2;
		Row.DefaultRecipeID = Recipe;
		Row.FootprintDiameterCm = CharterPolar::FootprintDiameterCm;
		return Row;
	};

	BuildingDefs.Empty();
	BuildingDefs.Add(TEXT("Burrow"),        MakeBuilding(TEXT("Burrow"),         1, 15,  0, 20, 20, 0, 0, 2, 4, NAME_None));
	BuildingDefs.Add(TEXT("CropPlot"),      MakeBuilding(TEXT("Crop Plot"),      1, 10,  0, 15, 20, 2, 3, 0, 0, TEXT("R_HarvestSeasonal")));
	BuildingDefs.Add(TEXT("LumberYard"),    MakeBuilding(TEXT("Lumber Yard"),    1, 12,  0, 20, 25, 2, 3, 0, 0, TEXT("R_ChopWood")));
	BuildingDefs.Add(TEXT("Kitchen"),       MakeBuilding(TEXT("Kitchen"),        2, 20, 15, 25, 35, 2, 3, 0, 0, TEXT("R_CookMeals")));
	BuildingDefs.Add(TEXT("Workshop"),      MakeBuilding(TEXT("Workshop"),       3, 25, 25, 30, 45, 2, 3, 0, 0, TEXT("R_MakeCrafts")));
	BuildingDefs.Add(TEXT("FestivalStall"), MakeBuilding(TEXT("Festival Stall"), 3, 20, 20, 25, 40, 1, 2, 0, 0, TEXT("R_SellCrafts")));

	auto MakeRecipe = [](FName BID, FName OutRes, int32 OutQty, int32 Cycle, bool bSeasonal) -> FRecipeRow
	{
		FRecipeRow R;
		R.BuildingID = BID;
		R.OutputResource = OutRes;
		R.OutputQty = OutQty;
		R.CycleMs = Cycle;
		R.bUsesSeasonalOutput = bSeasonal;
		return R;
	};

	RecipeDefs.Empty();
	RecipeDefs.Add(TEXT("R_HarvestSeasonal"), MakeRecipe(TEXT("CropPlot"),      TEXT("Berries"), 2, CycleDurationMs, true));
	RecipeDefs.Add(TEXT("R_ChopWood"),        MakeRecipe(TEXT("LumberYard"),    TEXT("Wood"),    2, CycleDurationMs, false));
	RecipeDefs.Add(TEXT("R_CookMeals"),       MakeRecipe(TEXT("Kitchen"),       TEXT("Food"),    3, CycleDurationMs, false));
	RecipeDefs.Add(TEXT("R_MakeCrafts"),      MakeRecipe(TEXT("Workshop"),      TEXT("Crafts"),  2, CycleDurationMs, false));
	RecipeDefs.Add(TEXT("R_SellCrops"),       MakeRecipe(TEXT("FestivalStall"), TEXT("Coins"),   8, CycleDurationMs, false));
	RecipeDefs.Add(TEXT("R_SellCrafts"),      MakeRecipe(TEXT("FestivalStall"), TEXT("Coins"),  12, CycleDurationMs, false));

	auto MakeIng = [](FName RID, FName ResName, int32 Qty) -> FRecipeIngredientRow
	{
		FRecipeIngredientRow Row;
		Row.RecipeID = RID;
		Row.ResourceOrAnyCrop = ResName;
		Row.Quantity = Qty;
		return Row;
	};

	RecipeIngredientDefs.Empty();
	RecipeIngredientDefs.Add(MakeIng(TEXT("R_CookMeals"),  TEXT("AnyCrop"), 2));
	RecipeIngredientDefs.Add(MakeIng(TEXT("R_MakeCrafts"), TEXT("Wood"),    1));
	RecipeIngredientDefs.Add(MakeIng(TEXT("R_MakeCrafts"), TEXT("AnyCrop"), 1));
	RecipeIngredientDefs.Add(MakeIng(TEXT("R_SellCrops"),  TEXT("AnyCrop"), 2));
	RecipeIngredientDefs.Add(MakeIng(TEXT("R_SellCrafts"), TEXT("Crafts"),  1));

	auto MakeSpecies = [](const TCHAR* Name, FName A, FName B, int32 Bps, float Speed, int32 MoodBonus) -> FSpeciesRow
	{
		FSpeciesRow Row;
		Row.DisplayName = FText::FromString(Name);
		Row.BonusBuildingA = A;
		Row.BonusBuildingB = B;
		Row.BonusYieldBps = Bps;
		Row.MoveSpeedMult = Speed;
		Row.DailyAssignedMoodBonus = MoodBonus;
		return Row;
	};

	SpeciesDefs.Empty();
	SpeciesDefs.Add(ESpecies::Bear, MakeSpecies(TEXT("Bear"), TEXT("LumberYard"), TEXT("Workshop"),      3000, 0.85f, 0));
	SpeciesDefs.Add(ESpecies::Fox,  MakeSpecies(TEXT("Fox"),  TEXT("CropPlot"),   TEXT("FestivalStall"), 2500, 1.25f, 0));
	SpeciesDefs.Add(ESpecies::Owl,  MakeSpecies(TEXT("Owl"),  TEXT("Kitchen"),    TEXT("Workshop"),      2500, 1.00f, 1));

	auto MakePolicy = [](const TCHAR* Name, int32 Tier, int32 Pair, int32 StallBps, int32 GlobBps, int32 CropBps,
		int32 ExtraSlots, int32 Tax, int32 MoodBonus, int32 FestRewBps, int32 FestRefBps) -> FPolicyRow
	{
		FPolicyRow Row;
		Row.DisplayName = FText::FromString(Name);
		Row.Tier = Tier;
		Row.PairGroup = Pair;
		Row.StallCoinBps = StallBps;
		Row.GlobalYieldBps = GlobBps;
		Row.CropYieldBps = CropBps;
		Row.ExtraProdSlots = ExtraSlots;
		Row.GuildTaxPer4Pop = Tax;
		Row.NormalShiftMoodBonus = MoodBonus;
		Row.FestivalRewardBps = FestRewBps;
		Row.FestivalCropRefundBps = FestRefBps;
		return Row;
	};

	PolicyDefs.Empty();
	PolicyDefs.Add(TEXT("NightMarket"),      MakePolicy(TEXT("Night Market"),      1, 1, 3000,     0, -1000, 0, 0, 0,    0,    0));
	PolicyDefs.Add(TEXT("EarlyRest"),        MakePolicy(TEXT("Early Rest"),        1, 1,    0,     0,     0, 0, 0, 4,    0,    0));
	PolicyDefs.Add(TEXT("ApprenticeShifts"), MakePolicy(TEXT("Apprentice Shifts"), 2, 2,    0, -1500,     0, 1, 0, 0,    0,    0));
	PolicyDefs.Add(TEXT("MasterGuild"),      MakePolicy(TEXT("Master Guild"),      2, 2,    0,  2500,     0, 0, 1, 0,    0,    0));
	PolicyDefs.Add(TEXT("GrandFeast"),       MakePolicy(TEXT("Grand Feast"),       3, 3,    0,     0,     0, 0, 0, 0, 5000,    0));
	PolicyDefs.Add(TEXT("SurplusReserve"),   MakePolicy(TEXT("Surplus Reserve"),   3, 3,    0,     0,     0, 0, 0, 0,    0, 5000));

	auto MakeFest = [](const TCHAR* Name, int32 SIdx, int32 Wood, FName Crop, int32 CropQty, int32 Food,
		int32 Crafts, int32 Coins, int32 RewCoins, int32 RewPrestige, int32 MissMood, int32 Tier) -> FFestivalRow
	{
		FFestivalRow Row;
		Row.DisplayName = FText::FromString(Name);
		Row.SeasonIndex = SIdx;
		Row.ReqWood = Wood;
		Row.ReqCropType = Crop;
		Row.ReqCropQty = CropQty;
		Row.ReqFood = Food;
		Row.ReqCrafts = Crafts;
		Row.ReqCoins = Coins;
		Row.RewardCoins = RewCoins;
		Row.RewardPrestige = RewPrestige;
		Row.MissMoodPenalty = MissMood;
		Row.UnlocksTier = Tier;
		return Row;
	};

	FestivalDefs.Empty();
	FestivalDefs.Add(TEXT("SpringFair"),         MakeFest(TEXT("Blossom Fair"),         0, 35, TEXT("Berries"),  45,  0,  0,   0, 40, 100, -12, 2));
	FestivalDefs.Add(TEXT("SummerMarket"),       MakeFest(TEXT("Solstice Market"),      1,  0, TEXT("Melons"),   55, 30,  0,   0, 60, 150, -15, 3));
	FestivalDefs.Add(TEXT("AutumnFeast"),        MakeFest(TEXT("Harvest Feast"),        2,  0, TEXT("Pumpkins"), 65,  0, 25,   0, 90, 200, -15, 4));
	FestivalDefs.Add(TEXT("CharterRestoration"), MakeFest(TEXT("Charter Restoration"),  3, 80, TEXT("RootVeg"),  70,  0, 40, 160,  0, 500,   0, 4));

	auto MakeTrade = [](const TCHAR* Name, FName PayRes, int32 PayQty, FName RecRes, int32 RecQty) -> FMarketTradeRow
	{
		FMarketTradeRow Row;
		Row.DisplayName = FText::FromString(Name);
		Row.PayResource = PayRes;
		Row.PayQty = PayQty;
		Row.ReceiveResource = RecRes;
		Row.ReceiveQty = RecQty;
		return Row;
	};

	MarketTradeDefs.Empty();
	MarketTradeDefs.Add(TEXT("BuyWood"),      MakeTrade(TEXT("Buy 10 Wood"),      TEXT("Coins"),    15, TEXT("Wood"),  10));
	MarketTradeDefs.Add(TEXT("BuyFood"),      MakeTrade(TEXT("Buy 10 Food"),      TEXT("Coins"),    15, TEXT("Food"),  10));
	MarketTradeDefs.Add(TEXT("SellWood"),     MakeTrade(TEXT("Sell 10 Wood"),     TEXT("Wood"),     10, TEXT("Coins"),  5));
	MarketTradeDefs.Add(TEXT("SellBerries"),  MakeTrade(TEXT("Sell 10 Berries"),  TEXT("Berries"),  10, TEXT("Coins"),  6));
	MarketTradeDefs.Add(TEXT("SellMelons"),   MakeTrade(TEXT("Sell 10 Melons"),   TEXT("Melons"),   10, TEXT("Coins"),  6));
	MarketTradeDefs.Add(TEXT("SellPumpkins"), MakeTrade(TEXT("Sell 10 Pumpkins"), TEXT("Pumpkins"), 10, TEXT("Coins"),  6));
	MarketTradeDefs.Add(TEXT("SellRootVeg"),  MakeTrade(TEXT("Sell 10 Root Veg"), TEXT("RootVeg"),  10, TEXT("Coins"),  6));
}

void UVillageSubsystem::LoadDataTablesFromAssets()
{
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Buildings.DT_Buildings")))
	{
		TMap<FName, FBuildingRow> Loaded;
		DT->ForeachRow<FBuildingRow>(TEXT("CharterLoad"), [&Loaded](const FName& Key, const FBuildingRow& Row)
		{
			Loaded.Add(Key, Row);
		});
		if (Loaded.Num() > 0) BuildingDefs = MoveTemp(Loaded);
	}
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Resources.DT_Resources")))
	{
		DT->ForeachRow<FResourceRow>(TEXT("CharterLoad"), [this](const FName& Key, const FResourceRow& Row)
		{
			EResourceType Res;
			if (ResourceNameToEnum(Key, Res))
			{
				StorageCaps.Add(Res, Row.StorageCap);
			}
		});
	}
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Recipes.DT_Recipes")))
	{
		TMap<FName, FRecipeRow> Loaded;
		DT->ForeachRow<FRecipeRow>(TEXT("CharterLoad"), [&Loaded](const FName& Key, const FRecipeRow& Row)
		{
			Loaded.Add(Key, Row);
		});
		if (Loaded.Num() > 0) RecipeDefs = MoveTemp(Loaded);
	}
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_RecipeIngredients.DT_RecipeIngredients")))
	{
		TArray<FRecipeIngredientRow> Loaded;
		DT->ForeachRow<FRecipeIngredientRow>(TEXT("CharterLoad"), [&Loaded](const FName&, const FRecipeIngredientRow& Row)
		{
			Loaded.Add(Row);
		});
		if (Loaded.Num() > 0) RecipeIngredientDefs = MoveTemp(Loaded);
	}
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Policies.DT_Policies")))
	{
		TMap<FName, FPolicyRow> Loaded;
		DT->ForeachRow<FPolicyRow>(TEXT("CharterLoad"), [&Loaded](const FName& Key, const FPolicyRow& Row)
		{
			Loaded.Add(Key, Row);
		});
		if (Loaded.Num() > 0) PolicyDefs = MoveTemp(Loaded);
	}
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Festivals.DT_Festivals")))
	{
		TMap<FName, FFestivalRow> Loaded;
		DT->ForeachRow<FFestivalRow>(TEXT("CharterLoad"), [&Loaded](const FName& Key, const FFestivalRow& Row)
		{
			Loaded.Add(Key, Row);
		});
		if (Loaded.Num() > 0) FestivalDefs = MoveTemp(Loaded);
	}
	if (UDataTable* DT = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_MarketTrades.DT_MarketTrades")))
	{
		TMap<FName, FMarketTradeRow> Loaded;
		DT->ForeachRow<FMarketTradeRow>(TEXT("CharterLoad"), [&Loaded](const FName& Key, const FMarketTradeRow& Row)
		{
			Loaded.Add(Key, Row);
		});
		if (Loaded.Num() > 0) MarketTradeDefs = MoveTemp(Loaded);
	}
}

void UVillageSubsystem::StartNewGame()
{
	if (BuildingDefs.Num() == 0)
	{
		LoadDefinitionFallbacks();
	}

	Year = 1;
	CurrentSeason = ESeason::Spring;
	SeasonDay = 1;
	DayOfYear = 1;
	DayTimeMs = 0;
	SimSpeed = 0;
	LastNonZeroSpeed = 1;
	AccumulatorMs = 0;
	bHasBlockingModal = false;

	Mood = 70;
	ConsecutiveZeroMoodDays = 0;
	UnlockedTier = 1;
	NextBuildingInstanceID = 3;
	NextVillagerID = 4;
	NextSpawnSpeciesIndex = 0;
	bHasWonOnce = false;
	bFirstAssignTutorialShown = false;
	CurrentYearFestivalsCompleted = 0;

	Resources.Empty();
	Resources.Add(EResourceType::Wood, 40);
	Resources.Add(EResourceType::Berries, 12);
	Resources.Add(EResourceType::Melons, 0);
	Resources.Add(EResourceType::Pumpkins, 0);
	Resources.Add(EResourceType::RootVeg, 0);
	Resources.Add(EResourceType::Food, 16);
	Resources.Add(EResourceType::Crafts, 0);
	Resources.Add(EResourceType::Coins, 25);
	Resources.Add(EResourceType::Prestige, 0);

	UnlockedRings.Empty();
	UnlockedRings.Add(1);

	UnlockedBuildings.Empty();
	UnlockedBuildings.Add(TEXT("Burrow"));
	UnlockedBuildings.Add(TEXT("CropPlot"));
	UnlockedBuildings.Add(TEXT("LumberYard"));

	ActivePolicyIDs.Empty();
	CurrentYearSubmittedFestivals.Empty();
	MissedFestivalsHistory.Empty();
	CompletedTutorials.Empty();
	ModalQueue.Empty();

	Buildings.Empty();
	{
		FBuildingState Burrow;
		Burrow.InstanceID = 1;
		Burrow.BuildingID = TEXT("Burrow");
		Burrow.Ring = 1;
		Burrow.Sector = 0;
		Burrow.Level = 1;
		Burrow.State = EBuildingState::Active;
		Burrow.PaidWoodCost = 15;
		Burrow.PaidCoinCost = 0;
		Buildings.Add(Burrow);

		FBuildingState Lumber;
		Lumber.InstanceID = 2;
		Lumber.BuildingID = TEXT("LumberYard");
		Lumber.Ring = 1;
		Lumber.Sector = 2;
		Lumber.Level = 1;
		Lumber.State = EBuildingState::Active;
		Lumber.PaidWoodCost = 12;
		Lumber.PaidCoinCost = 0;
		Buildings.Add(Lumber);
	}

	Villagers.Empty();
	const ESpecies StartingSpecies[4] = { ESpecies::Bear, ESpecies::Fox, ESpecies::Fox, ESpecies::Owl };
	for (int32 i = 0; i < 4; ++i)
	{
		FVillagerState V;
		V.VillagerID = i;
		V.Species = StartingSpecies[i];
		V.bIsHungry = false;
		V.AssignedBuildingID = -1;
		V.CycleProgressMs = 0;
		Villagers.Add(V);
	}

	RecalculatePopCap();
	QueueModalEvent(EModalEvent::TutorialIntro);

	UE_LOG(LogCharterSim, Log, TEXT("New game initialized: Y%d S%d D%d, Pop %d/%d, Mood %d"),
		Year, static_cast<int32>(CurrentSeason), SeasonDay, Villagers.Num(), PopCap, Mood);

	OnClockUpdated.Broadcast(Year, CurrentSeason, SeasonDay, DayTimeMs);
	OnSimSpeedChanged.Broadcast(SimSpeed);
	OnFullStateRestored.Broadcast();
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
}

void UVillageSubsystem::SetSimSpeed(int32 NewSpeed)
{
	if (NewSpeed != 0 && NewSpeed != 1 && NewSpeed != 2 && NewSpeed != 4)
	{
		return;
	}
	if (NewSpeed > 0)
	{
		LastNonZeroSpeed = NewSpeed;
	}
	if (SimSpeed != NewSpeed)
	{
		SimSpeed = NewSpeed;
		OnSimSpeedChanged.Broadcast(SimSpeed);
	}
}

void UVillageSubsystem::TogglePause()
{
	SetSimSpeed(SimSpeed == 0 ? LastNonZeroSpeed : 0);
}

void UVillageSubsystem::SetHasBlockingModal(bool bBlocking)
{
	bHasBlockingModal = bBlocking;
}

void UVillageSubsystem::ContinueEndlessMode()
{
	AdvanceToNextYear();
}

EModalEvent UVillageSubsystem::PopModalQueue()
{
	if (ModalQueue.Num() == 0)
	{
		return EModalEvent::None;
	}
	const EModalEvent Front = ModalQueue[0];
	ModalQueue.RemoveAt(0);
	return Front;
}

FHUDStateSnapshot UVillageSubsystem::BuildHUDStateSnapshot() const
{
	FHUDStateSnapshot Snap;
	Snap.Year = Year;
	Snap.Season = CurrentSeason;
	Snap.SeasonDay = SeasonDay;
	Snap.DayOfYear = DayOfYear;
	Snap.DayTimeMs = DayTimeMs;
	Snap.SimSpeed = SimSpeed;
	Snap.Population = Villagers.Num();
	Snap.PopCap = PopCap;
	Snap.Mood = Mood;
	Snap.UnlockedTier = UnlockedTier;
	Snap.Resources = Resources;
	return Snap;
}

uint32 UVillageSubsystem::ComputeStateHash() const
{
	const UVillageSaveGame* Temp = BuildSaveGameObject();
	return Temp ? Temp->ChecksumCRC32 : 0;
}

void UVillageSubsystem::StepFixed100Ms()
{
	bool bStateDirty = false;
	DayTimeMs += FixedTickMs; // Always +100ms, never scaled by SimSpeed

	// 1. Construction & Upgrade Timers (ascending BuildingInstanceID)
	for (FBuildingState& B : Buildings)
	{
		if (B.State == EBuildingState::Constructing)
		{
			const FBuildingRow* Def = FindBuildingDef(B.BuildingID);
			const int32 Duration = Def ? Def->BuildDurationMs : ConstructionDurationMs;
			B.ProgressMs += FixedTickMs;
			if (B.ProgressMs >= Duration)
			{
				B.ProgressMs = 0;
				B.State = EBuildingState::Active;
				RecalculatePopCap();
				OnBuildingChanged.Broadcast(B.InstanceID);
				bStateDirty = true;
			}
		}
		else if (B.State == EBuildingState::Upgrading)
		{
			const FBuildingRow* Def = FindBuildingDef(B.BuildingID);
			const int32 Duration = Def ? Def->UpgradeDurationMs : UpgradeDurationMs;
			B.ProgressMs += FixedTickMs;
			if (B.ProgressMs >= Duration)
			{
				B.ProgressMs = 0;
				B.Level = 2;
				B.State = EBuildingState::Active;
				B.PaidUpgradeWood = 0;
				B.PaidUpgradeCoins = 0;
				RecalculatePopCap();
				OnBuildingChanged.Broadcast(B.InstanceID);
				bStateDirty = true;
			}
		}
	}

	// 2. Worker Production Cycles
	ProcessProductionTick(bStateDirty);

	// 3. Day Rollover Check
	if (DayTimeMs >= DayDurationMs)
	{
		DayTimeMs -= DayDurationMs;
		ProcessDailyRollover();
		bStateDirty = true;
	}

	OnClockUpdated.Broadcast(Year, CurrentSeason, SeasonDay, DayTimeMs);
	if (bStateDirty)
	{
		OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	}
}

void UVillageSubsystem::ProcessProductionTick(bool& bOutStateDirty)
{
	for (FBuildingState& B : Buildings)
	{
		if (B.State != EBuildingState::Active || B.AssignedVillagerIDs.Num() == 0)
		{
			B.StatusBadge = EBuildingBadge::None;
			continue;
		}

		EResourceType OutResource = EResourceType::Wood;
		FName ActiveRecipeID = NAME_None;
		const FRecipeRow* Recipe = ResolveActiveRecipe(B, OutResource, ActiveRecipeID);
		if (!Recipe)
		{
			continue;
		}

		const bool bStorageFull = GetResource(OutResource) >= GetStorageCap(OutResource);
		bool bAnyWaitingInput = false;

		for (int32 VID : B.AssignedVillagerIDs)
		{
			FVillagerState* V = FindVillagerMutable(VID);
			if (!V)
			{
				continue;
			}

			if (bStorageFull)
			{
				B.StatusBadge = EBuildingBadge::StorageFull;
				continue;
			}

			// Re-resolve recipe dynamically for FestivalStall Auto mode between workers
			EResourceType WorkerOutRes = OutResource;
			FName WorkerRecipeID = ActiveRecipeID;
			const FRecipeRow* WorkerRecipe = ResolveActiveRecipe(B, WorkerOutRes, WorkerRecipeID);
			if (!WorkerRecipe)
			{
				continue;
			}

			V->CycleProgressMs += FixedTickMs;
			if (V->CycleProgressMs >= WorkerRecipe->CycleMs)
			{
				if (CanConsumeRecipeInputs(WorkerRecipeID))
				{
					ConsumeRecipeInputs(WorkerRecipeID);
					V->CycleProgressMs -= WorkerRecipe->CycleMs;
					const int32 YieldMilli = ComputeWorkerYieldMilli(B, *V, *WorkerRecipe);
					B.OutputBufferMilli += YieldMilli;
					const int32 Whole = B.OutputBufferMilli / 1000;
					B.OutputBufferMilli %= 1000;
					if (Whole > 0)
					{
						TryAddResource(WorkerOutRes, Whole);
						OnHarvestPop.Broadcast(B.InstanceID, WorkerOutRes);
					}
					bOutStateDirty = true;
				}
				else
				{
					V->CycleProgressMs = WorkerRecipe->CycleMs;
					bAnyWaitingInput = true;
				}
			}
		}

		B.StatusBadge = bStorageFull ? EBuildingBadge::StorageFull
			: (bAnyWaitingInput ? EBuildingBadge::WaitingForInput : EBuildingBadge::None);
	}
}

void UVillageSubsystem::ProcessDailyRollover()
{
	SeasonDay++;
	DayOfYear++;

	// Daily upkeep, mood drift, recruitment (per spec order)
	ProcessDailyUpkeep();
	ProcessDailyMoodDrift();
	ProcessDailyRecruitment();

	// Tutorial & policy triggers
	if (Year == 1 && DayOfYear == 2 && !HasPolicyForTier(1))
	{
		QueueModalEvent(EModalEvent::PolicyTier1);
	}

	if (SeasonDay == 5)
	{
		QueueModalEvent(EModalEvent::FestivalWindowOpen);
	}

	if (SeasonDay > DaysPerSeason)
	{
		ProcessSeasonRollover();
	}
}

void UVillageSubsystem::ProcessDailyUpkeep()
{
	// Step 1: MasterGuild Tax (if active)
	if (HasPolicy(TEXT("MasterGuild")))
	{
		const int32 GuildTax = FMath::Max(1, Villagers.Num() / 4);
		for (int32 i = 0; i < GuildTax; ++i)
		{
			if (GetResource(EResourceType::Food) >= 1)
			{
				TrySpendResource(EResourceType::Food, 1);
			}
			else
			{
				EResourceType Crop = EResourceType::Berries;
				if (FindHighestCrop(Crop))
				{
					TrySpendResource(Crop, 1);
				}
				else
				{
					ApplyMoodDelta(-5);
					BroadcastToast(FText::FromString(TEXT("Guild Upkeep Shortfall (-5 Mood)")), true);
					break;
				}
			}
		}
	}

	// Step 2: Individual villager rations (ascending VillagerID)
	int32 UnfedCount = 0;
	for (FVillagerState& V : Villagers)
	{
		if (GetResource(EResourceType::Food) >= 1)
		{
			TrySpendResource(EResourceType::Food, 1);
			V.bIsHungry = false;
		}
		else
		{
			EResourceType Crop = EResourceType::Berries;
			if (FindFirstAvailableRawCrop(Crop))
			{
				TrySpendResource(Crop, 1);
				V.bIsHungry = false;
			}
			else
			{
				V.bIsHungry = true;
				++UnfedCount;
			}
		}
	}

	// Starvation penalty applied once per day
	if (UnfedCount > 0)
	{
		ApplyMoodDelta(-10);
	}
}

void UVillageSubsystem::ProcessDailyMoodDrift()
{
	int32 CrunchBuildings = 0;
	bool bHasNormalStaffed = false;

	for (const FBuildingState& B : Buildings)
	{
		if (B.State == EBuildingState::Active && B.AssignedVillagerIDs.Num() > 0)
		{
			if (B.ShiftState == EShiftState::Crunch)
			{
				++CrunchBuildings;
			}
			else
			{
				bHasNormalStaffed = true;
			}
		}
	}

	int32 Delta = -3 * CrunchBuildings;
	if (HasPolicy(TEXT("EarlyRest")) && bHasNormalStaffed)
	{
		Delta += 4;
	}

	for (const FVillagerState& V : Villagers)
	{
		if (V.Species == ESpecies::Owl && V.AssignedBuildingID > 0)
		{
			if (const FBuildingState* B = FindBuildingConst(V.AssignedBuildingID))
			{
				if (B->State == EBuildingState::Active)
				{
					Delta += 1;
				}
			}
		}
	}

	ApplyMoodDelta(Delta);

	if (Mood < 20)
	{
		for (FBuildingState& B : Buildings)
		{
			if (B.ShiftState == EShiftState::Crunch)
			{
				B.ShiftState = EShiftState::Normal;
				OnBuildingChanged.Broadcast(B.InstanceID);
			}
		}
	}

	if (Mood == 0)
	{
		++ConsecutiveZeroMoodDays;
		if (ConsecutiveZeroMoodDays >= 3)
		{
			QueueModalEvent(EModalEvent::LowMoodWarning);
		}
	}
	else
	{
		ConsecutiveZeroMoodDays = 0;
	}
}

void UVillageSubsystem::ProcessDailyRecruitment()
{
	if (Villagers.Num() < PopCap && GetResource(EResourceType::Food) >= 10 && Mood >= 30)
	{
		const ESpecies Order[3] = { ESpecies::Bear, ESpecies::Fox, ESpecies::Owl };
		FVillagerState NewV;
		NewV.VillagerID = NextVillagerID++;
		NewV.Species = Order[NextSpawnSpeciesIndex];
		NextSpawnSpeciesIndex = (NextSpawnSpeciesIndex + 1) % 3;
		NewV.bIsHungry = false;
		NewV.AssignedBuildingID = -1;
		NewV.CycleProgressMs = 0;
		Villagers.Add(NewV);
		OnVillagerChanged.Broadcast(NewV.VillagerID);
		BroadcastToast(FText::FromString(FString::Printf(TEXT("A new %s joined the village!"), *GetSpeciesDisplayName(NewV.Species))), false);
	}
}

void UVillageSubsystem::ProcessSeasonRollover()
{
	const int32 SeasonIdx = static_cast<int32>(CurrentSeason);
	const FName CurrentFestID = GetFestivalIDForSeason(CurrentSeason);

	if (!CurrentYearSubmittedFestivals.Contains(CurrentFestID))
	{
		MissedFestivalsHistory.Add(MakeYearScopedID(Year, CurrentFestID));
		if (const FFestivalRow* FRow = FestivalDefs.Find(CurrentFestID))
		{
			if (FRow->MissMoodPenalty != 0)
			{
				ApplyMoodDelta(FRow->MissMoodPenalty);
			}
			UnlockTier(FRow->UnlocksTier);
		}
	}

	if (SeasonIdx == 3)
	{
		AdvanceToNextYear();
		return;
	}

	CurrentSeason = static_cast<ESeason>(SeasonIdx + 1);
	SeasonDay = 1;
	UnlockTier(SeasonIdx + 2);

	for (FBuildingState& B : Buildings)
	{
		if (B.BuildingID == TEXT("CropPlot"))
		{
			B.OutputBufferMilli = 0;
			for (int32 VID : B.AssignedVillagerIDs)
			{
				if (FVillagerState* V = FindVillagerMutable(VID))
				{
					V->CycleProgressMs = 0;
				}
			}
		}
	}

	if (CurrentSeason == ESeason::Summer && !HasPolicyForTier(2))
	{
		QueueModalEvent(EModalEvent::PolicyTier2);
	}
	else if (CurrentSeason == ESeason::Autumn && !HasPolicyForTier(3))
	{
		QueueModalEvent(EModalEvent::PolicyTier3);
	}

	SetSimSpeed(0);
	QueueModalEvent(EModalEvent::SeasonRolloverCard);
	OnSeasonChanged.Broadcast(CurrentSeason);

	// Autosave only in real game worlds (skip inside headless unit tests)
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		SaveGameToSlot(AutoSaveSlot);
	}
}

void UVillageSubsystem::AdvanceToNextYear()
{
	Year++;
	CurrentSeason = ESeason::Spring;
	SeasonDay = 1;
	DayOfYear = 1;
	DayTimeMs = 0;
	CurrentYearFestivalsCompleted = 0;
	CurrentYearSubmittedFestivals.Empty();

	for (FBuildingState& B : Buildings)
	{
		if (B.BuildingID == TEXT("CropPlot"))
		{
			B.OutputBufferMilli = 0;
			for (int32 VID : B.AssignedVillagerIDs)
			{
				if (FVillagerState* V = FindVillagerMutable(VID))
				{
					V->CycleProgressMs = 0;
				}
			}
		}
	}

	SetSimSpeed(0);
	QueueModalEvent(EModalEvent::SeasonRolloverCard);
	OnSeasonChanged.Broadcast(CurrentSeason);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());

	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		SaveGameToSlot(AutoSaveSlot);
	}
}

void UVillageSubsystem::UnlockTier(int32 NewTier)
{
	if (NewTier <= UnlockedTier)
	{
		return;
	}
	UnlockedTier = FMath::Clamp(NewTier, 1, 4);

	if (UnlockedTier >= 2)
	{
		UnlockedRings.Add(2);
		UnlockedBuildings.Add(TEXT("Kitchen"));
	}
	if (UnlockedTier >= 3)
	{
		UnlockedRings.Add(3);
		UnlockedBuildings.Add(TEXT("Workshop"));
		UnlockedBuildings.Add(TEXT("FestivalStall"));
	}
}

void UVillageSubsystem::SetMoodForTest(int32 NewMood)
{
	Mood = FMath::Clamp(NewMood, 0, 100);
}

void UVillageSubsystem::ApplyMoodDelta(int32 Delta)
{
	Mood = FMath::Clamp(Mood + Delta, 0, 100);
}

void UVillageSubsystem::RecalculatePopCap()
{
	int32 NewCap = BaseCharterTreePopCap;
	for (const FBuildingState& B : Buildings)
	{
		if (B.State == EBuildingState::Constructing)
		{
			continue;
		}
		if (const FBuildingRow* Def = FindBuildingDef(B.BuildingID))
		{
			NewCap += (B.Level >= 2) ? Def->PopCapLv2 : Def->PopCapLv1;
		}
	}
	PopCap = NewCap;
}

void UVillageSubsystem::QueueModalEvent(EModalEvent Event)
{
	if (Event == EModalEvent::None)
	{
		return;
	}
	ModalQueue.Add(Event);
	OnModalQueued.Broadcast(Event);
}

void UVillageSubsystem::BroadcastToast(const FText& Message, bool bIsError)
{
	OnToastMessage.Broadcast(Message, bIsError);
}

bool UVillageSubsystem::HasPolicyForTier(int32 Tier) const
{
	if (Tier == 1)
	{
		return ActivePolicyIDs.Contains(TEXT("NightMarket")) || ActivePolicyIDs.Contains(TEXT("EarlyRest"));
	}
	if (Tier == 2)
	{
		return ActivePolicyIDs.Contains(TEXT("ApprenticeShifts")) || ActivePolicyIDs.Contains(TEXT("MasterGuild"));
	}
	if (Tier == 3)
	{
		return ActivePolicyIDs.Contains(TEXT("GrandFeast")) || ActivePolicyIDs.Contains(TEXT("SurplusReserve"));
	}
	return false;
}

int32 UVillageSubsystem::GetStorageCap(EResourceType Resource) const
{
	if (const int32* Found = StorageCaps.Find(Resource))
	{
		return *Found;
	}
	return 999;
}

int32 UVillageSubsystem::GetResource(EResourceType Resource) const
{
	if (const int32* Found = Resources.Find(Resource))
	{
		return *Found;
	}
	return 0;
}

bool UVillageSubsystem::TryAddResource(EResourceType Resource, int32 Amount)
{
	if (Amount <= 0)
	{
		return false;
	}
	const int32 Current = GetResource(Resource);
	const int32 NewVal = FMath::Min(Current + Amount, GetStorageCap(Resource));
	if (NewVal != Current)
	{
		Resources.Add(Resource, NewVal);
		OnResourceChanged.Broadcast(Resource, NewVal);
	}
	return true;
}

bool UVillageSubsystem::TrySpendResource(EResourceType Resource, int32 Amount)
{
	if (Amount < 0)
	{
		return false;
	}
	const int32 Current = GetResource(Resource);
	if (Current < Amount)
	{
		return false;
	}
	const int32 NewVal = Current - Amount;
	Resources.Add(Resource, NewVal);
	OnResourceChanged.Broadcast(Resource, NewVal);
	return true;
}

bool UVillageSubsystem::ResourceNameToEnum(FName ResourceName, EResourceType& OutResource)
{
	if (ResourceName == TEXT("Wood"))     { OutResource = EResourceType::Wood; return true; }
	if (ResourceName == TEXT("Berries"))  { OutResource = EResourceType::Berries; return true; }
	if (ResourceName == TEXT("Melons"))   { OutResource = EResourceType::Melons; return true; }
	if (ResourceName == TEXT("Pumpkins")) { OutResource = EResourceType::Pumpkins; return true; }
	if (ResourceName == TEXT("RootVeg"))  { OutResource = EResourceType::RootVeg; return true; }
	if (ResourceName == TEXT("Food"))     { OutResource = EResourceType::Food; return true; }
	if (ResourceName == TEXT("Crafts"))   { OutResource = EResourceType::Crafts; return true; }
	if (ResourceName == TEXT("Coins"))    { OutResource = EResourceType::Coins; return true; }
	if (ResourceName == TEXT("Prestige")) { OutResource = EResourceType::Prestige; return true; }
	return false;
}

EResourceType UVillageSubsystem::GetSeasonalCrop(ESeason Season)
{
	switch (Season)
	{
	case ESeason::Spring: return EResourceType::Berries;
	case ESeason::Summer: return EResourceType::Melons;
	case ESeason::Autumn: return EResourceType::Pumpkins;
	case ESeason::Winter: return EResourceType::RootVeg;
	default:              return EResourceType::Berries;
	}
}

FString UVillageSubsystem::GetSeasonDisplayName(ESeason Season)
{
	switch (Season)
	{
	case ESeason::Spring: return TEXT("Spring");
	case ESeason::Summer: return TEXT("Summer");
	case ESeason::Autumn: return TEXT("Autumn");
	case ESeason::Winter: return TEXT("Winter");
	default:              return TEXT("Spring");
	}
}

FString UVillageSubsystem::GetResourceDisplayName(EResourceType Resource)
{
	switch (Resource)
	{
	case EResourceType::Wood:     return TEXT("Wood");
	case EResourceType::Berries:  return TEXT("Berries");
	case EResourceType::Melons:   return TEXT("Melons");
	case EResourceType::Pumpkins: return TEXT("Pumpkins");
	case EResourceType::RootVeg:  return TEXT("Root Veg");
	case EResourceType::Food:     return TEXT("Food");
	case EResourceType::Crafts:   return TEXT("Crafts");
	case EResourceType::Coins:    return TEXT("Coins");
	case EResourceType::Prestige: return TEXT("Prestige");
	default:                      return TEXT("Unknown");
	}
}

FString UVillageSubsystem::GetSpeciesDisplayName(ESpecies Species)
{
	switch (Species)
	{
	case ESpecies::Bear: return TEXT("Bear");
	case ESpecies::Fox:  return TEXT("Fox");
	case ESpecies::Owl:  return TEXT("Owl");
	default:             return TEXT("Villager");
	}
}

ECommandError UVillageSubsystem::TryMarketTrade(FName TradeID)
{
	const FMarketTradeRow* Trade = FindMarketTradeDef(TradeID);
	if (!Trade)
	{
		return ECommandError::InvalidTarget;
	}

	EResourceType PayRes = EResourceType::Coins;
	EResourceType RecRes = EResourceType::Wood;
	if (!ResourceNameToEnum(Trade->PayResource, PayRes) || !ResourceNameToEnum(Trade->ReceiveResource, RecRes))
	{
		return ECommandError::InvalidTarget;
	}

	if (GetResource(PayRes) < Trade->PayQty)
	{
		BroadcastToast(FText::FromString(TEXT("Not enough resources for trade.")), true);
		return ECommandError::InsufficientResources;
	}

	if (GetResource(RecRes) >= GetStorageCap(RecRes))
	{
		BroadcastToast(FText::FromString(TEXT("Target storage is full.")), true);
		return ECommandError::StorageFull;
	}

	TrySpendResource(PayRes, Trade->PayQty);
	TryAddResource(RecRes, Trade->ReceiveQty);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

bool UVillageSubsystem::IsSlotOccupied(int32 Ring, int32 Sector) const
{
	for (const FBuildingState& B : Buildings)
	{
		if (B.Ring == Ring && B.Sector == Sector)
		{
			return true;
		}
	}
	return false;
}

bool UVillageSubsystem::GetBuildingByID(int32 InstanceID, FBuildingState& OutBuilding) const
{
	if (const FBuildingState* Found = FindBuildingConst(InstanceID))
	{
		OutBuilding = *Found;
		return true;
	}
	return false;
}

bool UVillageSubsystem::GetVillagerByID(int32 VillagerID, FVillagerState& OutVillager) const
{
	if (const FVillagerState* Found = FindVillagerConst(VillagerID))
	{
		OutVillager = *Found;
		return true;
	}
	return false;
}

bool UVillageSubsystem::GetBuildingDef(FName BuildingID, FBuildingRow& OutRow) const
{
	if (const FBuildingRow* Found = FindBuildingDef(BuildingID))
	{
		OutRow = *Found;
		return true;
	}
	return false;
}

bool UVillageSubsystem::GetPolicyRow(FName PolicyID, FPolicyRow& OutRow) const
{
	if (const FPolicyRow* Found = PolicyDefs.Find(PolicyID))
	{
		OutRow = *Found;
		return true;
	}
	return false;
}

bool UVillageSubsystem::GetFestivalRow(FName FestivalID, FFestivalRow& OutRow) const
{
	if (const FFestivalRow* Found = FestivalDefs.Find(FestivalID))
	{
		OutRow = *Found;
		return true;
	}
	return false;
}

TArray<FName> UVillageSubsystem::GetAllMarketTradeIDs() const
{
	static const FName OrderedTrades[] = {
		TEXT("BuyWood"), TEXT("BuyFood"), TEXT("SellWood"),
		TEXT("SellBerries"), TEXT("SellMelons"), TEXT("SellPumpkins"), TEXT("SellRootVeg")
	};
	TArray<FName> Out;
	for (const FName& ID : OrderedTrades)
	{
		if (MarketTradeDefs.Contains(ID))
		{
			Out.Add(ID);
		}
	}
	return Out;
}

bool UVillageSubsystem::GetMarketTradeRow(FName TradeID, FMarketTradeRow& OutRow) const
{
	if (const FMarketTradeRow* Found = FindMarketTradeDef(TradeID))
	{
		OutRow = *Found;
		return true;
	}
	return false;
}

bool UVillageSubsystem::GetUpgradeCosts(int32 BuildingInstanceID, int32& OutWoodCost, int32& OutCoinCost) const
{
	const FBuildingState* B = FindBuildingConst(BuildingInstanceID);
	if (!B)
	{
		return false;
	}
	const FBuildingRow* Def = FindBuildingDef(B->BuildingID);
	if (!Def)
	{
		return false;
	}
	const int32 MultBps = (UnlockedTier >= 4) ? (10000 - Tier4UpgradeDiscountBps) : 10000;
	OutWoodCost = (Def->UpgradeWoodCost * MultBps) / 10000;
	OutCoinCost = (Def->UpgradeCoinCost * MultBps) / 10000;
	return true;
}

int32 UVillageSubsystem::GetEffectiveMaxSlots(const FBuildingState& Building) const
{
	const FBuildingRow* Def = FindBuildingDef(Building.BuildingID);
	if (!Def || Def->BaseSlotsLv1 <= 0)
	{
		return 0;
	}
	int32 Slots = (Building.Level >= 2) ? Def->BaseSlotsLv2 : Def->BaseSlotsLv1;
	if (HasPolicy(TEXT("ApprenticeShifts")))
	{
		Slots += 1;
	}
	return Slots;
}

ECommandError UVillageSubsystem::TryPlaceBuilding(FName BuildingID, int32 Ring, int32 Sector, int32& OutInstanceID)
{
	OutInstanceID = 0;

	if (!CharterPolar::IsValidSlot(Ring, Sector))
	{
		return ECommandError::InvalidTarget;
	}
	if (!UnlockedRings.Contains(Ring))
	{
		BroadcastToast(FText::FromString(TEXT("That ring is still locked.")), true);
		return ECommandError::RingLocked;
	}
	if (IsSlotOccupied(Ring, Sector))
	{
		BroadcastToast(FText::FromString(TEXT("That slot is already occupied.")), true);
		return ECommandError::SlotOccupied;
	}
	const FBuildingRow* Def = FindBuildingDef(BuildingID);
	if (!Def)
	{
		return ECommandError::InvalidTarget;
	}
	if (!UnlockedBuildings.Contains(BuildingID))
	{
		BroadcastToast(FText::FromString(TEXT("That building is still locked.")), true);
		return ECommandError::BuildingLocked;
	}
	if (GetResource(EResourceType::Wood) < Def->WoodCost || GetResource(EResourceType::Coins) < Def->CoinCost)
	{
		BroadcastToast(FText::FromString(TEXT("Not enough Wood or Coins.")), true);
		return ECommandError::InsufficientResources;
	}

	if (Def->WoodCost > 0)
	{
		TrySpendResource(EResourceType::Wood, Def->WoodCost);
	}
	if (Def->CoinCost > 0)
	{
		TrySpendResource(EResourceType::Coins, Def->CoinCost);
	}

	FBuildingState NewBuilding;
	NewBuilding.InstanceID = NextBuildingInstanceID++;
	NewBuilding.BuildingID = BuildingID;
	NewBuilding.Ring = Ring;
	NewBuilding.Sector = Sector;
	NewBuilding.Level = 1;
	NewBuilding.State = EBuildingState::Constructing;
	NewBuilding.ProgressMs = 0;
	NewBuilding.PaidWoodCost = Def->WoodCost;
	NewBuilding.PaidCoinCost = Def->CoinCost;

	Buildings.Add(NewBuilding);
	OutInstanceID = NewBuilding.InstanceID;

	OnBuildingChanged.Broadcast(NewBuilding.InstanceID);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TryCancelConstruction(int32 BuildingInstanceID)
{
	FBuildingState* B = FindBuildingMutable(BuildingInstanceID);
	if (!B || B->State != EBuildingState::Constructing)
	{
		return ECommandError::InvalidTarget;
	}

	if (B->PaidWoodCost > 0)
	{
		TryAddResource(EResourceType::Wood, B->PaidWoodCost);
	}
	if (B->PaidCoinCost > 0)
	{
		TryAddResource(EResourceType::Coins, B->PaidCoinCost);
	}

	Buildings.RemoveAll([BuildingInstanceID](const FBuildingState& Item)
	{
		return Item.InstanceID == BuildingInstanceID;
	});

	OnBuildingChanged.Broadcast(BuildingInstanceID);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TryUpgradeBuilding(int32 BuildingInstanceID)
{
	FBuildingState* B = FindBuildingMutable(BuildingInstanceID);
	if (!B || B->State != EBuildingState::Active || B->Level != 1)
	{
		return ECommandError::InvalidTarget;
	}

	int32 WoodCost = 0;
	int32 CoinCost = 0;
	if (!GetUpgradeCosts(BuildingInstanceID, WoodCost, CoinCost))
	{
		return ECommandError::InvalidTarget;
	}

	if (GetResource(EResourceType::Wood) < WoodCost || GetResource(EResourceType::Coins) < CoinCost)
	{
		BroadcastToast(FText::FromString(TEXT("Not enough Wood or Coins to upgrade.")), true);
		return ECommandError::InsufficientResources;
	}

	if (WoodCost > 0)
	{
		TrySpendResource(EResourceType::Wood, WoodCost);
	}
	if (CoinCost > 0)
	{
		TrySpendResource(EResourceType::Coins, CoinCost);
	}

	B->State = EBuildingState::Upgrading;
	B->ProgressMs = 0;
	B->PaidUpgradeWood = WoodCost;
	B->PaidUpgradeCoins = CoinCost;

	OnBuildingChanged.Broadcast(BuildingInstanceID);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TryDemolishBuilding(int32 BuildingInstanceID)
{
	if (BuildingInstanceID <= 0)
	{
		return ECommandError::InvalidTarget;
	}

	FBuildingState* B = FindBuildingMutable(BuildingInstanceID);
	if (!B || (B->State != EBuildingState::Active && B->State != EBuildingState::Upgrading))
	{
		return ECommandError::InvalidTarget;
	}

	int32 TotalWoodRefund = B->PaidWoodCost / 2;
	int32 TotalCoinRefund = 0;
	if (B->State == EBuildingState::Upgrading)
	{
		TotalWoodRefund += B->PaidUpgradeWood;
		TotalCoinRefund += B->PaidUpgradeCoins;
	}

	if (TotalWoodRefund > 0)
	{
		TryAddResource(EResourceType::Wood, TotalWoodRefund);
	}
	if (TotalCoinRefund > 0)
	{
		TryAddResource(EResourceType::Coins, TotalCoinRefund);
	}

	const TArray<int32> AssignedCopy = B->AssignedVillagerIDs;
	for (int32 VID : AssignedCopy)
	{
		if (FVillagerState* V = FindVillagerMutable(VID))
		{
			V->AssignedBuildingID = -1;
			V->CycleProgressMs = 0;
			OnVillagerChanged.Broadcast(VID);
		}
	}

	Buildings.RemoveAll([BuildingInstanceID](const FBuildingState& Item)
	{
		return Item.InstanceID == BuildingInstanceID;
	});

	RecalculatePopCap();
	OnBuildingChanged.Broadcast(BuildingInstanceID);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TryAssignWorker(int32 BuildingInstanceID, int32 VillagerID)
{
	FBuildingState* Target = FindBuildingMutable(BuildingInstanceID);
	FVillagerState* V = FindVillagerMutable(VillagerID);
	if (!Target || !V || Target->State != EBuildingState::Active)
	{
		return ECommandError::InvalidTarget;
	}

	const int32 MaxSlots = GetEffectiveMaxSlots(*Target);
	if (MaxSlots <= 0)
	{
		return ECommandError::InvalidTarget;
	}
	if (Target->AssignedVillagerIDs.Contains(VillagerID))
	{
		return ECommandError::None;
	}
	if (Target->AssignedVillagerIDs.Num() >= MaxSlots)
	{
		BroadcastToast(FText::FromString(TEXT("No open worker slots.")), true);
		return ECommandError::SlotsFull;
	}

	// Atomic reassignment from previous building
	if (V->AssignedBuildingID != -1)
	{
		if (FBuildingState* OldB = FindBuildingMutable(V->AssignedBuildingID))
		{
			OldB->AssignedVillagerIDs.Remove(VillagerID);
			OnBuildingChanged.Broadcast(OldB->InstanceID);
		}
	}

	V->AssignedBuildingID = BuildingInstanceID;
	V->CycleProgressMs = 0;
	Target->AssignedVillagerIDs.Add(VillagerID);
	Target->AssignedVillagerIDs.Sort(); // Stable ascending VillagerID order

	if (!bFirstAssignTutorialShown)
	{
		bFirstAssignTutorialShown = true;
		QueueModalEvent(EModalEvent::TutorialControls);
	}

	OnBuildingChanged.Broadcast(BuildingInstanceID);
	OnVillagerChanged.Broadcast(VillagerID);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TryUnassignWorker(int32 VillagerID)
{
	FVillagerState* V = FindVillagerMutable(VillagerID);
	if (!V)
	{
		return ECommandError::InvalidTarget;
	}
	if (V->AssignedBuildingID != -1)
	{
		const int32 OldBID = V->AssignedBuildingID;
		if (FBuildingState* OldB = FindBuildingMutable(OldBID))
		{
			OldB->AssignedVillagerIDs.Remove(VillagerID);
			OnBuildingChanged.Broadcast(OldBID);
		}
		V->AssignedBuildingID = -1;
		V->CycleProgressMs = 0;
		OnVillagerChanged.Broadcast(VillagerID);
		OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	}
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TrySetShift(int32 BuildingInstanceID, EShiftState NewShift)
{
	FBuildingState* B = FindBuildingMutable(BuildingInstanceID);
	if (!B || GetEffectiveMaxSlots(*B) <= 0)
	{
		return ECommandError::InvalidTarget;
	}
	if (NewShift == EShiftState::Crunch && Mood < 20)
	{
		BroadcastToast(FText::FromString(TEXT("Crunch disabled while Mood is below 20%.")), true);
		return ECommandError::CrunchDisabledLowMood;
	}
	B->ShiftState = NewShift;
	OnBuildingChanged.Broadcast(BuildingInstanceID);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TrySetRecipeMode(int32 BuildingInstanceID, ERecipeMode NewMode)
{
	FBuildingState* B = FindBuildingMutable(BuildingInstanceID);
	if (!B || B->BuildingID != TEXT("FestivalStall"))
	{
		return ECommandError::InvalidTarget;
	}
	B->RecipeMode = NewMode;
	OnBuildingChanged.Broadcast(BuildingInstanceID);
	return ECommandError::None;
}

ECommandError UVillageSubsystem::TrySelectPolicy(FName PolicyID)
{
	const FPolicyRow* Row = PolicyDefs.Find(PolicyID);
	if (!Row)
	{
		return ECommandError::InvalidTarget;
	}
	if (HasPolicyForTier(Row->Tier))
	{
		BroadcastToast(FText::FromString(TEXT("Policy already chosen for this tier.")), true);
		return ECommandError::PolicyAlreadyChosen;
	}

	ActivePolicyIDs.Add(PolicyID);
	BroadcastToast(FText::FromString(FString::Printf(TEXT("Enacted policy: %s"), *Row->DisplayName.ToString())), false);
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

FName UVillageSubsystem::GetFestivalIDForSeason(ESeason Season) const
{
	switch (Season)
	{
	case ESeason::Spring: return TEXT("SpringFair");
	case ESeason::Summer: return TEXT("SummerMarket");
	case ESeason::Autumn: return TEXT("AutumnFeast");
	case ESeason::Winter: return TEXT("CharterRestoration");
	default:              return TEXT("SpringFair");
	}
}

FFestivalRequirements UVillageSubsystem::GetFestivalRequirements(FName FestivalID, int32 OverrideYear) const
{
	FFestivalRequirements Out;
	const FFestivalRow* FRow = FestivalDefs.Find(FestivalID);
	if (!FRow)
	{
		return Out;
	}

	const int32 TargetYear = (OverrideYear > 0) ? OverrideYear : Year;
	auto ScaleForYear = [TargetYear](int32 BaseQty, int32 Cap) -> int32
	{
		if (BaseQty <= 0)
		{
			return 0;
		}
		int64 Num = BaseQty;
		int64 Den = 1;
		for (int32 i = 0; i < FMath::Max(0, TargetYear - 1); ++i)
		{
			Num *= 5;
			Den *= 4;
			// Prevent int64 overflow at very high years
			if (Num > 1000000000000LL)
			{
				Num /= Den;
				Den = 1;
			}
		}
		const int64 Scaled = Num / Den;
		const int64 MaxAllowed = (static_cast<int64>(Cap) * 80LL) / 100LL;
		return static_cast<int32>(FMath::Min(Scaled, MaxAllowed));
	};

	ResourceNameToEnum(FRow->ReqCropType, Out.CropType);

	const int32 DiscBps = (FestivalID == TEXT("CharterRestoration"))
		? FMath::Min(3, CurrentYearFestivalsCompleted) * 1500
		: 0;
	const int32 MultBps = 10000 - DiscBps;
	Out.DiscountBps = DiscBps;

	Out.Wood    = (ScaleForYear(FRow->ReqWood,    GetStorageCap(EResourceType::Wood))    * MultBps) / 10000;
	Out.CropQty = (ScaleForYear(FRow->ReqCropQty, GetStorageCap(Out.CropType))           * MultBps) / 10000;
	Out.Food    = (ScaleForYear(FRow->ReqFood,    GetStorageCap(EResourceType::Food))    * MultBps) / 10000;
	Out.Crafts  = (ScaleForYear(FRow->ReqCrafts,  GetStorageCap(EResourceType::Crafts))  * MultBps) / 10000;
	Out.Coins   = (ScaleForYear(FRow->ReqCoins,   GetStorageCap(EResourceType::Coins))   * MultBps) / 10000;
	return Out;
}

ECommandError UVillageSubsystem::TrySubmitFestival(FName FestivalID)
{
	const FFestivalRow* FRow = FestivalDefs.Find(FestivalID);
	if (!FRow)
	{
		return ECommandError::InvalidTarget;
	}
	if (static_cast<int32>(CurrentSeason) != FRow->SeasonIndex || !IsFestivalWindowOpen())
	{
		BroadcastToast(FText::FromString(TEXT("Festival window is closed (open Days 5-6).")), true);
		return ECommandError::FestivalWindowClosed;
	}
	if (CurrentYearSubmittedFestivals.Contains(FestivalID))
	{
		BroadcastToast(FText::FromString(TEXT("Festival already submitted this year.")), true);
		return ECommandError::FestivalAlreadySubmitted;
	}

	const FFestivalRequirements Reqs = GetFestivalRequirements(FestivalID);
	if (GetResource(EResourceType::Wood) < Reqs.Wood
		|| GetResource(Reqs.CropType) < Reqs.CropQty
		|| GetResource(EResourceType::Food) < Reqs.Food
		|| GetResource(EResourceType::Crafts) < Reqs.Crafts
		|| GetResource(EResourceType::Coins) < Reqs.Coins)
	{
		BroadcastToast(FText::FromString(TEXT("Not enough goods for the festival order.")), true);
		return ECommandError::InsufficientResources;
	}

	// Atomic deductions
	if (Reqs.Wood > 0)    TrySpendResource(EResourceType::Wood, Reqs.Wood);
	if (Reqs.CropQty > 0) TrySpendResource(Reqs.CropType, Reqs.CropQty);
	if (Reqs.Food > 0)    TrySpendResource(EResourceType::Food, Reqs.Food);
	if (Reqs.Crafts > 0)  TrySpendResource(EResourceType::Crafts, Reqs.Crafts);
	if (Reqs.Coins > 0)   TrySpendResource(EResourceType::Coins, Reqs.Coins);

	// SurplusReserve refund
	if (HasPolicy(TEXT("SurplusReserve")) && Reqs.CropQty > 0)
	{
		TryAddResource(Reqs.CropType, Reqs.CropQty / 2);
	}

	// GrandFeast reward multiplier
	const int32 RewardMultBps = HasPolicy(TEXT("GrandFeast")) ? 15000 : 10000;
	const int32 CoinReward = (FRow->RewardCoins * RewardMultBps) / 10000;
	const int32 PrestigeReward = (FRow->RewardPrestige * RewardMultBps) / 10000;
	if (CoinReward > 0)     TryAddResource(EResourceType::Coins, CoinReward);
	if (PrestigeReward > 0) TryAddResource(EResourceType::Prestige, PrestigeReward);

	CurrentYearSubmittedFestivals.Add(FestivalID);

	if (FestivalID == TEXT("CharterRestoration"))
	{
		bHasWonOnce = true;
		SetSimSpeed(0);
		OnCharterBloomed.Broadcast();
		QueueModalEvent(EModalEvent::Victory);
		BroadcastToast(FText::FromString(TEXT("The Charter Tree blooms in full glory!")), false);
	}
	else
	{
		CurrentYearFestivalsCompleted++;
		UnlockTier(FRow->UnlocksTier);
		BroadcastToast(FText::FromString(FString::Printf(TEXT("%s complete! +%d Prestige"), *FRow->DisplayName.ToString(), PrestigeReward)), false);
	}

	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return ECommandError::None;
}

const FRecipeRow* UVillageSubsystem::ResolveActiveRecipe(const FBuildingState& B, EResourceType& OutResource, FName& OutRecipeID) const
{
	if (B.BuildingID == TEXT("FestivalStall"))
	{
		if (B.RecipeMode == ERecipeMode::SellCrafts)
		{
			OutRecipeID = TEXT("R_SellCrafts");
		}
		else if (B.RecipeMode == ERecipeMode::SellCrops)
		{
			OutRecipeID = TEXT("R_SellCrops");
		}
		else
		{
			OutRecipeID = (GetResource(EResourceType::Crafts) >= 1) ? TEXT("R_SellCrafts") : TEXT("R_SellCrops");
		}
		OutResource = EResourceType::Coins;
		return RecipeDefs.Find(OutRecipeID);
	}

	const FBuildingRow* BDef = FindBuildingDef(B.BuildingID);
	if (!BDef || BDef->DefaultRecipeID.IsNone())
	{
		return nullptr;
	}
	OutRecipeID = BDef->DefaultRecipeID;
	const FRecipeRow* R = RecipeDefs.Find(OutRecipeID);
	if (!R)
	{
		return nullptr;
	}
	if (R->bUsesSeasonalOutput)
	{
		OutResource = GetSeasonalCrop(CurrentSeason);
	}
	else
	{
		ResourceNameToEnum(R->OutputResource, OutResource);
	}
	return R;
}

bool UVillageSubsystem::CanConsumeRecipeInputs(FName RecipeID) const
{
	int32 NeededWood = 0;
	int32 NeededCrafts = 0;
	int32 NeededAnyCrop = 0;

	for (const FRecipeIngredientRow& Ing : RecipeIngredientDefs)
	{
		if (Ing.RecipeID != RecipeID) continue;
		if (Ing.ResourceOrAnyCrop == TEXT("AnyCrop")) NeededAnyCrop += Ing.Quantity;
		else if (Ing.ResourceOrAnyCrop == TEXT("Wood")) NeededWood += Ing.Quantity;
		else if (Ing.ResourceOrAnyCrop == TEXT("Crafts")) NeededCrafts += Ing.Quantity;
	}

	if (GetResource(EResourceType::Wood) < NeededWood) return false;
	if (GetResource(EResourceType::Crafts) < NeededCrafts) return false;
	if (NeededAnyCrop > 0)
	{
		EResourceType BestCrop = EResourceType::Berries;
		if (!FindHighestCrop(BestCrop) || GetResource(BestCrop) < NeededAnyCrop)
		{
			return false;
		}
	}
	return true;
}

void UVillageSubsystem::ConsumeRecipeInputs(FName RecipeID)
{
	for (const FRecipeIngredientRow& Ing : RecipeIngredientDefs)
	{
		if (Ing.RecipeID != RecipeID) continue;
		if (Ing.ResourceOrAnyCrop == TEXT("AnyCrop"))
		{
			EResourceType BestCrop = EResourceType::Berries;
			if (FindHighestCrop(BestCrop))
			{
				TrySpendResource(BestCrop, Ing.Quantity);
			}
		}
		else
		{
			EResourceType Res = EResourceType::Wood;
			if (ResourceNameToEnum(Ing.ResourceOrAnyCrop, Res))
			{
				TrySpendResource(Res, Ing.Quantity);
			}
		}
	}
}

int32 UVillageSubsystem::ComputeWorkerYieldMilli(const FBuildingState& B, const FVillagerState& V, const FRecipeRow& Recipe) const
{
	const int32 UpgradeMultBps = (B.Level >= 2) ? 12500 : 10000;

	int32 SpeciesBps = 0;
	if (const FSpeciesRow* SRow = SpeciesDefs.Find(V.Species))
	{
		if (B.BuildingID == SRow->BonusBuildingA || B.BuildingID == SRow->BonusBuildingB)
		{
			SpeciesBps = SRow->BonusYieldBps;
		}
	}

	const int32 ShiftBps = (B.ShiftState == EShiftState::Crunch) ? 5000 : 0;

	int32 PolicyYieldBps = 0;
	for (const FName& PID : ActivePolicyIDs)
	{
		if (const FPolicyRow* PRow = PolicyDefs.Find(PID))
		{
			PolicyYieldBps += PRow->GlobalYieldBps;
			if (B.BuildingID == TEXT("FestivalStall")) PolicyYieldBps += PRow->StallCoinBps;
			if (B.BuildingID == TEXT("CropPlot"))      PolicyYieldBps += PRow->CropYieldBps;
		}
	}

	const int32 Tier4Bps = (UnlockedTier >= 4) ? Tier4GlobalYieldBps : 0;
	const int32 MoodBps = GetMoodYieldBps();
	const int32 HungerBps = V.bIsHungry ? -2500 : 0;

	const int32 TotalBps = FMath::Max(2500, 10000 + SpeciesBps + ShiftBps + PolicyYieldBps + Tier4Bps + MoodBps + HungerBps);
	const int64 Numerator = static_cast<int64>(Recipe.OutputQty) * 1000LL
		* static_cast<int64>(UpgradeMultBps) * static_cast<int64>(TotalBps);
	return static_cast<int32>(Numerator / (10000LL * 10000LL));
}

int32 UVillageSubsystem::GetMoodYieldBps() const
{
	if (Mood >= 80) return 1500;
	if (Mood >= 40) return 0;
	if (Mood >= 20) return -2000;
	return -5000;
}

bool UVillageSubsystem::FindHighestCrop(EResourceType& OutCrop) const
{
	static const EResourceType CropOrder[4] = {
		EResourceType::Berries, EResourceType::Melons, EResourceType::Pumpkins, EResourceType::RootVeg
	};
	int32 BestQty = 0;
	EResourceType BestCrop = EResourceType::Berries;
	for (EResourceType Crop : CropOrder)
	{
		const int32 Qty = GetResource(Crop);
		if (Qty > BestQty)
		{
			BestQty = Qty;
			BestCrop = Crop;
		}
	}
	if (BestQty > 0)
	{
		OutCrop = BestCrop;
		return true;
	}
	return false;
}

bool UVillageSubsystem::FindFirstAvailableRawCrop(EResourceType& OutCrop) const
{
	static const EResourceType CropOrder[4] = {
		EResourceType::Berries, EResourceType::Melons, EResourceType::Pumpkins, EResourceType::RootVeg
	};
	for (EResourceType Crop : CropOrder)
	{
		if (GetResource(Crop) >= 1)
		{
			OutCrop = Crop;
			return true;
		}
	}
	return false;
}

FName UVillageSubsystem::MakeYearScopedID(int32 InYear, FName ID) const
{
	return FName(*FString::Printf(TEXT("Y%d_%s"), InYear, *ID.ToString()));
}

// ---------------------------------------------------------------------------
// Persistence (SaveVersion 2, CRC32 + Atomic Backup Fallback)
// ---------------------------------------------------------------------------

UVillageSaveGame* UVillageSubsystem::BuildSaveGameObject() const
{
	UVillageSaveGame* SaveObj = NewObject<UVillageSaveGame>();
	SaveObj->SaveVersion = UVillageSaveGame::CurrentSaveVersion;
	SaveObj->Year = Year;
	SaveObj->SeasonIndex = static_cast<int32>(CurrentSeason);
	SaveObj->DayInSeason = SeasonDay;
	SaveObj->DayOfYear = DayOfYear;
	SaveObj->DayTimeMs = DayTimeMs;
	SaveObj->AccumulatorMs = AccumulatorMs;

	SaveObj->Mood = Mood;
	SaveObj->ConsecutiveZeroMoodDays = ConsecutiveZeroMoodDays;
	SaveObj->UnlockedTier = UnlockedTier;
	SaveObj->NextBuildingInstanceID = NextBuildingInstanceID;
	SaveObj->NextVillagerID = NextVillagerID;
	SaveObj->NextSpawnSpeciesIndex = NextSpawnSpeciesIndex;
	SaveObj->bHasWonOnce = bHasWonOnce;
	SaveObj->bFirstAssignTutorialShown = bFirstAssignTutorialShown;
	SaveObj->CurrentYearFestivalsCompleted = CurrentYearFestivalsCompleted;

	SaveObj->Resources = Resources;
	SaveObj->UnlockedRings = UnlockedRings.Array();
	SaveObj->UnlockedBuildings = UnlockedBuildings.Array();
	SaveObj->ActivePolicyIDs = ActivePolicyIDs;
	SaveObj->CurrentYearSubmittedFestivals = CurrentYearSubmittedFestivals;
	SaveObj->MissedFestivalsHistory = MissedFestivalsHistory;
	SaveObj->CompletedTutorials = CompletedTutorials;

	SaveObj->Buildings.Reserve(Buildings.Num());
	for (const FBuildingState& B : Buildings)
	{
		FBuildingSaveData SD;
		SD.InstanceID = B.InstanceID;
		SD.BuildingID = B.BuildingID;
		SD.Ring = B.Ring;
		SD.Sector = B.Sector;
		SD.Level = B.Level;
		SD.State = B.State;
		SD.ProgressMs = B.ProgressMs;
		SD.PaidWoodCost = B.PaidWoodCost;
		SD.PaidCoinCost = B.PaidCoinCost;
		SD.PaidUpgradeWood = B.PaidUpgradeWood;
		SD.PaidUpgradeCoins = B.PaidUpgradeCoins;
		SD.ShiftState = B.ShiftState;
		SD.RecipeMode = B.RecipeMode;
		SD.OutputBufferMilli = B.OutputBufferMilli;
		SD.StatusBadge = B.StatusBadge;
		SD.AssignedVillagerIDs = B.AssignedVillagerIDs;
		SaveObj->Buildings.Add(SD);
	}

	SaveObj->Villagers.Reserve(Villagers.Num());
	for (const FVillagerState& V : Villagers)
	{
		FVillagerSaveData SD;
		SD.VillagerID = V.VillagerID;
		SD.Species = V.Species;
		SD.bIsHungry = V.bIsHungry;
		SD.AssignedBuildingID = V.AssignedBuildingID;
		SD.CycleProgressMs = V.CycleProgressMs;
		SaveObj->Villagers.Add(SD);
	}

	SaveObj->ChecksumCRC32 = SaveObj->ComputePayloadCRC32();
	return SaveObj;
}

bool UVillageSubsystem::ApplySaveGameObject(const UVillageSaveGame* SaveObj, FString& OutError)
{
	if (!SaveObj)
	{
		OutError = TEXT("Save file unreadable.");
		return false;
	}
	if (!SaveObj->ValidateIntegrity(OutError))
	{
		return false;
	}

	Year = SaveObj->Year;
	CurrentSeason = static_cast<ESeason>(SaveObj->SeasonIndex);
	SeasonDay = SaveObj->DayInSeason;
	DayOfYear = SaveObj->DayOfYear;
	DayTimeMs = SaveObj->DayTimeMs;
	AccumulatorMs = SaveObj->AccumulatorMs;
	SimSpeed = 0; // Always restore paused
	LastNonZeroSpeed = 1;
	bHasBlockingModal = false;

	Mood = SaveObj->Mood;
	ConsecutiveZeroMoodDays = SaveObj->ConsecutiveZeroMoodDays;
	UnlockedTier = SaveObj->UnlockedTier;
	NextBuildingInstanceID = SaveObj->NextBuildingInstanceID;
	NextVillagerID = SaveObj->NextVillagerID;
	NextSpawnSpeciesIndex = SaveObj->NextSpawnSpeciesIndex;
	bHasWonOnce = SaveObj->bHasWonOnce;
	bFirstAssignTutorialShown = SaveObj->bFirstAssignTutorialShown;
	CurrentYearFestivalsCompleted = SaveObj->CurrentYearFestivalsCompleted;

	Resources = SaveObj->Resources;
	UnlockedRings = TSet<int32>(SaveObj->UnlockedRings);
	UnlockedBuildings = TSet<FName>(SaveObj->UnlockedBuildings);
	ActivePolicyIDs = SaveObj->ActivePolicyIDs;
	CurrentYearSubmittedFestivals = SaveObj->CurrentYearSubmittedFestivals;
	MissedFestivalsHistory = SaveObj->MissedFestivalsHistory;
	CompletedTutorials = SaveObj->CompletedTutorials;
	ModalQueue.Empty();

	Buildings.Empty();
	for (const FBuildingSaveData& SD : SaveObj->Buildings)
	{
		FBuildingState B;
		B.InstanceID = SD.InstanceID;
		B.BuildingID = SD.BuildingID;
		B.Ring = SD.Ring;
		B.Sector = SD.Sector;
		B.Level = SD.Level;
		B.State = SD.State;
		B.ProgressMs = SD.ProgressMs;
		B.PaidWoodCost = SD.PaidWoodCost;
		B.PaidCoinCost = SD.PaidCoinCost;
		B.PaidUpgradeWood = SD.PaidUpgradeWood;
		B.PaidUpgradeCoins = SD.PaidUpgradeCoins;
		B.ShiftState = SD.ShiftState;
		B.RecipeMode = SD.RecipeMode;
		B.OutputBufferMilli = SD.OutputBufferMilli;
		B.StatusBadge = SD.StatusBadge;
		B.AssignedVillagerIDs = SD.AssignedVillagerIDs;
		B.AssignedVillagerIDs.Sort();
		Buildings.Add(B);
	}
	Buildings.Sort([](const FBuildingState& A, const FBuildingState& B)
	{
		return A.InstanceID < B.InstanceID;
	});

	Villagers.Empty();
	for (const FVillagerSaveData& SD : SaveObj->Villagers)
	{
		FVillagerState V;
		V.VillagerID = SD.VillagerID;
		V.Species = SD.Species;
		V.bIsHungry = SD.bIsHungry;
		V.AssignedBuildingID = SD.AssignedBuildingID;
		V.CycleProgressMs = SD.CycleProgressMs;
		Villagers.Add(V);
	}
	Villagers.Sort([](const FVillagerState& A, const FVillagerState& B)
	{
		return A.VillagerID < B.VillagerID;
	});

	RecalculatePopCap();
	OnClockUpdated.Broadcast(Year, CurrentSeason, SeasonDay, DayTimeMs);
	OnSimSpeedChanged.Broadcast(SimSpeed);
	OnSeasonChanged.Broadcast(CurrentSeason);
	OnFullStateRestored.Broadcast();
	OnEconomyUpdated.Broadcast(BuildHUDStateSnapshot());
	return true;
}

bool UVillageSubsystem::DoesSaveExist(const FString& SlotName) const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

bool UVillageSubsystem::SaveGameToSlot(const FString& SlotName)
{
	// Copy existing primary slot to backup before overwriting
	const FString SaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	const FString PrimaryPath = SaveDir / (SlotName + TEXT(".sav"));
	const FString BackupSlot = SlotName + TEXT("_Backup");
	const FString BackupPath = SaveDir / (BackupSlot + TEXT(".sav"));
	if (IFileManager::Get().FileExists(*PrimaryPath))
	{
		IFileManager::Get().Copy(*BackupPath, *PrimaryPath, true);
	}

	UVillageSaveGame* SaveObj = BuildSaveGameObject();
	const bool bOK = UGameplayStatics::SaveGameToSlot(SaveObj, SlotName, 0);
	if (bOK)
	{
		BroadcastToast(FText::FromString(FString::Printf(TEXT("Saved game to %s."), *SlotName)), false);
	}
	else
	{
		BroadcastToast(FText::FromString(TEXT("Failed to save game.")), true);
	}
	return bOK;
}

bool UVillageSubsystem::TryLoadAndValidateSlot(const FString& SlotName, FString& OutError)
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		OutError = TEXT("Save file does not exist.");
		return false;
	}
	USaveGame* Raw = UGameplayStatics::LoadGameFromSlot(SlotName, 0);
	UVillageSaveGame* SaveObj = Cast<UVillageSaveGame>(Raw);
	if (!SaveObj)
	{
		OutError = TEXT("Save file unreadable.");
		return false;
	}
	return ApplySaveGameObject(SaveObj, OutError);
}

bool UVillageSubsystem::LoadGameFromSlot(const FString& SlotName)
{
	FString Error;
	if (TryLoadAndValidateSlot(SlotName, Error))
	{
		BroadcastToast(FText::FromString(TEXT("Game loaded (paused).")), false);
		return true;
	}

	// If newer version, do not silently fall back to older backup without telling user
	if (Error.Contains(TEXT("newer version")))
	{
		BroadcastToast(FText::FromString(Error), true);
		return false;
	}

	// Automatic backup recovery
	const FString BackupSlot = SlotName + TEXT("_Backup");
	FString BackupError;
	if (TryLoadAndValidateSlot(BackupSlot, BackupError))
	{
		BroadcastToast(FText::FromString(TEXT("Primary save corrupted; restored from backup.")), true);
		return true;
	}

	BroadcastToast(FText::FromString(TEXT("Save file unreadable. Please start a New Game.")), true);
	return false;
}

FBuildingState* UVillageSubsystem::FindBuildingMutable(int32 InstanceID)
{
	for (FBuildingState& B : Buildings)
	{
		if (B.InstanceID == InstanceID) return &B;
	}
	return nullptr;
}

const FBuildingState* UVillageSubsystem::FindBuildingConst(int32 InstanceID) const
{
	for (const FBuildingState& B : Buildings)
	{
		if (B.InstanceID == InstanceID) return &B;
	}
	return nullptr;
}

FVillagerState* UVillageSubsystem::FindVillagerMutable(int32 VillagerID)
{
	for (FVillagerState& V : Villagers)
	{
		if (V.VillagerID == VillagerID) return &V;
	}
	return nullptr;
}

const FVillagerState* UVillageSubsystem::FindVillagerConst(int32 VillagerID) const
{
	for (const FVillagerState& V : Villagers)
	{
		if (V.VillagerID == VillagerID) return &V;
	}
	return nullptr;
}

const FBuildingRow* UVillageSubsystem::FindBuildingDef(FName BuildingID) const
{
	return BuildingDefs.Find(BuildingID);
}

const FMarketTradeRow* UVillageSubsystem::FindMarketTradeDef(FName TradeID) const
{
	return MarketTradeDefs.Find(TradeID);
}
