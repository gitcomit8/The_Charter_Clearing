#include "VillageSubsystem.h"
#include "Engine/World.h"

void UVillageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadDefinitionFallbacks();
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
	MarketTradeDefs.Add(TEXT("BuyWood"),      MakeTrade(TEXT("Buy 10 Wood"),     TEXT("Coins"),    15, TEXT("Wood"),  10));
	MarketTradeDefs.Add(TEXT("BuyFood"),      MakeTrade(TEXT("Buy 10 Food"),     TEXT("Coins"),    15, TEXT("Food"),  10));
	MarketTradeDefs.Add(TEXT("SellWood"),     MakeTrade(TEXT("Sell 10 Wood"),    TEXT("Wood"),     10, TEXT("Coins"),  5));
	MarketTradeDefs.Add(TEXT("SellBerries"),  MakeTrade(TEXT("Sell 10 Berries"), TEXT("Berries"),  10, TEXT("Coins"),  6));
	MarketTradeDefs.Add(TEXT("SellMelons"),   MakeTrade(TEXT("Sell 10 Melons"),  TEXT("Melons"),   10, TEXT("Coins"),  6));
	MarketTradeDefs.Add(TEXT("SellPumpkins"), MakeTrade(TEXT("Sell 10 Pumpkins"),TEXT("Pumpkins"), 10, TEXT("Coins"),  6));
	MarketTradeDefs.Add(TEXT("SellRootVeg"),  MakeTrade(TEXT("Sell 10 Root Veg"),TEXT("RootVeg"),  10, TEXT("Coins"),  6));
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
	SimSpeed = 0; // Starts paused per spec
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
	ModalQueue.Empty();

	// Starting buildings (ascending InstanceID)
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

	// Starting villagers: Bear, Fox, Fox, Owl (ascending VillagerID)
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

	// 2. Day Rollover Check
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

void UVillageSubsystem::ProcessDailyRollover()
{
	SeasonDay++;
	DayOfYear++;

	// Tutorial & policy triggers per spec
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

void UVillageSubsystem::ProcessSeasonRollover()
{
	const int32 SeasonIdx = static_cast<int32>(CurrentSeason);
	if (SeasonIdx == 3)
	{
		AdvanceToNextYear();
		return;
	}

	CurrentSeason = static_cast<ESeason>(SeasonIdx + 1);
	SeasonDay = 1;

	// Soft tier progression on season rollover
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

	// Atomic execution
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

	// Atomic deduction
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

	// Atomic deduction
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
	// CharterTree (ID <= 0) cannot be demolished
	if (BuildingInstanceID <= 0)
	{
		return ECommandError::InvalidTarget;
	}

	FBuildingState* B = FindBuildingMutable(BuildingInstanceID);
	if (!B || (B->State != EBuildingState::Active && B->State != EBuildingState::Upgrading))
	{
		return ECommandError::InvalidTarget;
	}

	const int32 RefundWood = B->PaidWoodCost / 2;
	int32 TotalWoodRefund = RefundWood;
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

	// Unassign all workers without removing villagers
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

FBuildingState* UVillageSubsystem::FindBuildingMutable(int32 InstanceID)
{
	for (FBuildingState& B : Buildings)
	{
		if (B.InstanceID == InstanceID)
		{
			return &B;
		}
	}
	return nullptr;
}

const FBuildingState* UVillageSubsystem::FindBuildingConst(int32 InstanceID) const
{
	for (const FBuildingState& B : Buildings)
	{
		if (B.InstanceID == InstanceID)
		{
			return &B;
		}
	}
	return nullptr;
}

FVillagerState* UVillageSubsystem::FindVillagerMutable(int32 VillagerID)
{
	for (FVillagerState& V : Villagers)
	{
		if (V.VillagerID == VillagerID)
		{
			return &V;
		}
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
