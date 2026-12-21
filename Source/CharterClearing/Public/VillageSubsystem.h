#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "CharterTypes.h"
#include "VillageSaveGame.h"
#include "VillageSubsystem.generated.h"

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FFestivalRequirements
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Wood = 0;
	UPROPERTY(BlueprintReadOnly) EResourceType CropType = EResourceType::Berries;
	UPROPERTY(BlueprintReadOnly) int32 CropQty = 0;
	UPROPERTY(BlueprintReadOnly) int32 Food = 0;
	UPROPERTY(BlueprintReadOnly) int32 Crafts = 0;
	UPROPERTY(BlueprintReadOnly) int32 Coins = 0;
	UPROPERTY(BlueprintReadOnly) int32 DiscountBps = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FOnClockUpdated,
	int32, Year,
	ESeason, Season,
	int32, SeasonDay,
	int32, DayTimeMs
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnResourceChanged,
	EResourceType, Resource,
	int32, NewAmount
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnSimSpeedChanged,
	int32, NewSpeed
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnEconomyUpdated,
	const FHUDStateSnapshot&, Snapshot
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnBuildingChanged,
	int32, BuildingInstanceID
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnVillagerChanged,
	int32, VillagerID
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnSeasonChanged,
	ESeason, NewSeason
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnModalQueued,
	EModalEvent, ModalEvent
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnToastMessage,
	const FText&, Message,
	bool, bIsError
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCharterBloomed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFullStateRestored);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHarvestPop, int32, BuildingInstanceID, EResourceType, Resource);

UCLASS()
class CHARTERCLEARING_API UVillageSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// Subsystem lifecycle
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject interface
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	// Game lifecycle & clock controls
	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void StartNewGame();

	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void TickSimulation(float DeltaSeconds);

	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void SetSimSpeed(int32 NewSpeed);

	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void TogglePause();

	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void SetHasBlockingModal(bool bBlocking);

	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void ContinueEndlessMode();

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	bool HasBlockingModal() const { return bHasBlockingModal; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetSimSpeed() const { return SimSpeed; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetYear() const { return Year; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	ESeason GetSeason() const { return CurrentSeason; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetSeasonDay() const { return SeasonDay; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetDayOfYear() const { return DayOfYear; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetDayTimeMs() const { return DayTimeMs; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetAccumulatorMs() const { return AccumulatorMs; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetMood() const { return Mood; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetConsecutiveZeroMoodDays() const { return ConsecutiveZeroMoodDays; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetPopulation() const { return Villagers.Num(); }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetPopCap() const { return PopCap; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetUnlockedTier() const { return UnlockedTier; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	bool HasWonOnce() const { return bHasWonOnce; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	int32 GetCurrentYearFestivalsCompleted() const { return CurrentYearFestivalsCompleted; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	bool IsRingUnlocked(int32 Ring) const { return UnlockedRings.Contains(Ring); }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	bool IsBuildingUnlocked(FName BuildingID) const { return UnlockedBuildings.Contains(BuildingID); }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	bool HasPolicy(FName PolicyID) const { return ActivePolicyIDs.Contains(PolicyID); }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	const TArray<FName>& GetActivePolicies() const { return ActivePolicyIDs; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	const TArray<FName>& GetMissedFestivalsHistory() const { return MissedFestivalsHistory; }

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	EModalEvent PeekModalQueue() const { return ModalQueue.Num() > 0 ? ModalQueue[0] : EModalEvent::None; }

	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	EModalEvent PopModalQueue();

	UFUNCTION(BlueprintPure, Category = "Charter|Sim")
	FHUDStateSnapshot BuildHUDStateSnapshot() const;

	// Deterministic state hash (CRC32) for testing determinism & save/load equivalence
	uint32 ComputeStateHash() const;

	// Authoritative resource API (integer-only)
	UFUNCTION(BlueprintPure, Category = "Charter|Economy")
	int32 GetResource(EResourceType Resource) const;

	UFUNCTION(BlueprintPure, Category = "Charter|Economy")
	int32 GetStorageCap(EResourceType Resource) const;

	UFUNCTION(BlueprintCallable, Category = "Charter|Economy")
	bool TryAddResource(EResourceType Resource, int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Charter|Economy")
	bool TrySpendResource(EResourceType Resource, int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Charter|Economy")
	ECommandError TryMarketTrade(FName TradeID);

	// Authoritative building lifecycle API
	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool IsSlotOccupied(int32 Ring, int32 Sector) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	const TArray<FBuildingState>& GetBuildings() const { return Buildings; }

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	const TArray<FVillagerState>& GetVillagers() const { return Villagers; }

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetBuildingByID(int32 InstanceID, FBuildingState& OutBuilding) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetVillagerByID(int32 VillagerID, FVillagerState& OutVillager) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetBuildingDef(FName BuildingID, FBuildingRow& OutRow) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetPolicyRow(FName PolicyID, FPolicyRow& OutRow) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetFestivalRow(FName FestivalID, FFestivalRow& OutRow) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	TArray<FName> GetAllMarketTradeIDs() const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetMarketTradeRow(FName TradeID, FMarketTradeRow& OutRow) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	bool GetUpgradeCosts(int32 BuildingInstanceID, int32& OutWoodCost, int32& OutCoinCost) const;

	UFUNCTION(BlueprintPure, Category = "Charter|World")
	int32 GetEffectiveMaxSlots(const FBuildingState& Building) const;

	UFUNCTION(BlueprintCallable, Category = "Charter|World")
	ECommandError TryPlaceBuilding(FName BuildingID, int32 Ring, int32 Sector, int32& OutInstanceID);

	UFUNCTION(BlueprintCallable, Category = "Charter|World")
	ECommandError TryCancelConstruction(int32 BuildingInstanceID);

	UFUNCTION(BlueprintCallable, Category = "Charter|World")
	ECommandError TryUpgradeBuilding(int32 BuildingInstanceID);

	UFUNCTION(BlueprintCallable, Category = "Charter|World")
	ECommandError TryDemolishBuilding(int32 BuildingInstanceID);

	// Worker & shift API (Day 3)
	UFUNCTION(BlueprintCallable, Category = "Charter|Workforce")
	ECommandError TryAssignWorker(int32 BuildingInstanceID, int32 VillagerID);

	UFUNCTION(BlueprintCallable, Category = "Charter|Workforce")
	ECommandError TryUnassignWorker(int32 VillagerID);

	UFUNCTION(BlueprintCallable, Category = "Charter|Workforce")
	ECommandError TrySetShift(int32 BuildingInstanceID, EShiftState NewShift);

	UFUNCTION(BlueprintCallable, Category = "Charter|Workforce")
	ECommandError TrySetRecipeMode(int32 BuildingInstanceID, ERecipeMode NewMode);

	// Policies & festivals API (Day 4)
	UFUNCTION(BlueprintCallable, Category = "Charter|Progression")
	ECommandError TrySelectPolicy(FName PolicyID);

	UFUNCTION(BlueprintPure, Category = "Charter|Progression")
	FName GetFestivalIDForSeason(ESeason Season) const;

	UFUNCTION(BlueprintPure, Category = "Charter|Progression")
	bool IsFestivalSubmittedThisYear(FName FestivalID) const { return CurrentYearSubmittedFestivals.Contains(FestivalID); }

	UFUNCTION(BlueprintPure, Category = "Charter|Progression")
	bool IsFestivalWindowOpen() const { return SeasonDay == 5 || SeasonDay == 6; }

	UFUNCTION(BlueprintPure, Category = "Charter|Progression")
	FFestivalRequirements GetFestivalRequirements(FName FestivalID, int32 OverrideYear = -1) const;

	UFUNCTION(BlueprintCallable, Category = "Charter|Progression")
	ECommandError TrySubmitFestival(FName FestivalID);

	// Progression / test helpers
	UFUNCTION(BlueprintCallable, Category = "Charter|Sim")
	void UnlockTier(int32 NewTier);

	void SetMoodForTest(int32 NewMood);

	// Persistence API (SaveVersion 2, CRC32 + atomic backup recovery)
	UFUNCTION(BlueprintCallable, Category = "Charter|Save")
	bool SaveGameToSlot(const FString& SlotName = TEXT("CharterSave_01"));

	UFUNCTION(BlueprintCallable, Category = "Charter|Save")
	bool LoadGameFromSlot(const FString& SlotName = TEXT("CharterSave_01"));

	UFUNCTION(BlueprintPure, Category = "Charter|Save")
	bool DoesSaveExist(const FString& SlotName = TEXT("CharterSave_01")) const;

	// Serialization helpers (also used by headless tests without disk I/O)
	UVillageSaveGame* BuildSaveGameObject() const;
	bool ApplySaveGameObject(const UVillageSaveGame* SaveObj, FString& OutError);

	// Static display/conversion helpers
	static bool ResourceNameToEnum(FName ResourceName, EResourceType& OutResource);
	static EResourceType GetSeasonalCrop(ESeason Season);
	static FString GetSeasonDisplayName(ESeason Season);
	static FString GetResourceDisplayName(EResourceType Resource);
	static FString GetSpeciesDisplayName(ESpecies Species);

	// Fixed-timestep constants (ms)
	static constexpr int32 FixedTickMs = 100;
	static constexpr int32 DayDurationMs = 60000;
	static constexpr int32 DaysPerSeason = 6;
	static constexpr int32 MaxCatchUpTicksPerFrame = 40;
	static constexpr int32 ConstructionDurationMs = 10000;
	static constexpr int32 UpgradeDurationMs = 12000;
	static constexpr int32 BaseCharterTreePopCap = 2;
	static constexpr int32 Tier4UpgradeDiscountBps = 2000;
	static constexpr int32 Tier4GlobalYieldBps = 1000;
	static constexpr int32 CycleDurationMs = 10000;

	// Default save slots
	static constexpr const TCHAR* DefaultSaveSlot = TEXT("CharterSave_01");
	static constexpr const TCHAR* AutoSaveSlot = TEXT("CharterAutoSave");

	// Delegates for Blueprint / C++ presentation
	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnClockUpdated OnClockUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnResourceChanged OnResourceChanged;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnSimSpeedChanged OnSimSpeedChanged;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnEconomyUpdated OnEconomyUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnBuildingChanged OnBuildingChanged;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnVillagerChanged OnVillagerChanged;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnSeasonChanged OnSeasonChanged;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnModalQueued OnModalQueued;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnToastMessage OnToastMessage;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnCharterBloomed OnCharterBloomed;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnFullStateRestored OnFullStateRestored;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnHarvestPop OnHarvestPop;

private:
	void LoadDefinitionFallbacks();
	void LoadDataTablesFromAssets();
	void StepFixed100Ms();
	void ProcessProductionTick(bool& bOutStateDirty);
	void ProcessDailyRollover();
	void ProcessDailyUpkeep();
	void ProcessDailyMoodDrift();
	void ProcessDailyRecruitment();
	void ProcessSeasonRollover();
	void AdvanceToNextYear();
	void RecalculatePopCap();
	void ApplyMoodDelta(int32 Delta);
	void QueueModalEvent(EModalEvent Event);
	void BroadcastToast(const FText& Message, bool bIsError);
	bool HasPolicyForTier(int32 Tier) const;
	bool TryLoadAndValidateSlot(const FString& SlotName, FString& OutError);

	// Production math helpers
	const FRecipeRow* ResolveActiveRecipe(const FBuildingState& B, EResourceType& OutResource, FName& OutRecipeID) const;
	bool CanConsumeRecipeInputs(FName RecipeID) const;
	void ConsumeRecipeInputs(FName RecipeID);
	int32 ComputeWorkerYieldMilli(const FBuildingState& B, const FVillagerState& V, const FRecipeRow& Recipe) const;
	int32 GetMoodYieldBps() const;
	bool FindHighestCrop(EResourceType& OutCrop) const;
	bool FindFirstAvailableRawCrop(EResourceType& OutCrop) const;
	FName MakeYearScopedID(int32 InYear, FName ID) const;

	FBuildingState* FindBuildingMutable(int32 InstanceID);
	const FBuildingState* FindBuildingConst(int32 InstanceID) const;
	FVillagerState* FindVillagerMutable(int32 VillagerID);
	const FVillagerState* FindVillagerConst(int32 VillagerID) const;
	const FBuildingRow* FindBuildingDef(FName BuildingID) const;
	const FMarketTradeRow* FindMarketTradeDef(FName TradeID) const;

	// Authoritative definitions
	TMap<FName, FBuildingRow> BuildingDefs;
	TMap<FName, FRecipeRow> RecipeDefs;
	TArray<FRecipeIngredientRow> RecipeIngredientDefs;
	TMap<ESpecies, FSpeciesRow> SpeciesDefs;
	TMap<FName, FPolicyRow> PolicyDefs;
	TMap<FName, FFestivalRow> FestivalDefs;
	TMap<FName, FMarketTradeRow> MarketTradeDefs;
	TMap<EResourceType, int32> StorageCaps;

	// Simulation clock state (integer-only)
	int32 Year = 1;
	ESeason CurrentSeason = ESeason::Spring;
	int32 SeasonDay = 1;
	int32 DayOfYear = 1;
	int32 DayTimeMs = 0;
	int32 SimSpeed = 0; // 0 = Paused, 1, 2, 4
	int32 LastNonZeroSpeed = 1;
	int32 AccumulatorMs = 0;
	bool bHasBlockingModal = false;

	// Village state
	int32 Mood = 70;
	int32 ConsecutiveZeroMoodDays = 0;
	int32 PopCap = 4;
	int32 UnlockedTier = 1;
	int32 NextBuildingInstanceID = 3;
	int32 NextVillagerID = 4;
	int32 NextSpawnSpeciesIndex = 0;
	bool bHasWonOnce = false;
	bool bFirstAssignTutorialShown = false;
	int32 CurrentYearFestivalsCompleted = 0;

	UPROPERTY()
	TMap<EResourceType, int32> Resources;

	UPROPERTY()
	TArray<FBuildingState> Buildings;

	UPROPERTY()
	TArray<FVillagerState> Villagers;

	TSet<int32> UnlockedRings;
	TSet<FName> UnlockedBuildings;
	TArray<FName> ActivePolicyIDs;
	TArray<FName> CurrentYearSubmittedFestivals;
	TArray<FName> MissedFestivalsHistory;
	TArray<FName> CompletedTutorials;
	TArray<EModalEvent> ModalQueue;

	bool bIsInitialized = false;
};
