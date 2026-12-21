#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CharterTypes.h"
#include "VillageSaveGame.generated.h"

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FBuildingSaveData
{
	GENERATED_BODY()

	UPROPERTY() int32 InstanceID = 0;
	UPROPERTY() FName BuildingID;
	UPROPERTY() int32 Ring = 1;
	UPROPERTY() int32 Sector = 0;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() EBuildingState State = EBuildingState::Constructing;
	UPROPERTY() int32 ProgressMs = 0;
	UPROPERTY() int32 PaidWoodCost = 0;
	UPROPERTY() int32 PaidCoinCost = 0;
	UPROPERTY() int32 PaidUpgradeWood = 0;
	UPROPERTY() int32 PaidUpgradeCoins = 0;
	UPROPERTY() EShiftState ShiftState = EShiftState::Normal;
	UPROPERTY() ERecipeMode RecipeMode = ERecipeMode::Auto;
	UPROPERTY() int32 OutputBufferMilli = 0;
	UPROPERTY() EBuildingBadge StatusBadge = EBuildingBadge::None;
	UPROPERTY() TArray<int32> AssignedVillagerIDs;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FVillagerSaveData
{
	GENERATED_BODY()

	UPROPERTY() int32 VillagerID = 0;
	UPROPERTY() ESpecies Species = ESpecies::Bear;
	UPROPERTY() bool bIsHungry = false;
	UPROPERTY() int32 AssignedBuildingID = -1;
	UPROPERTY() int32 CycleProgressMs = 0;
};

UCLASS()
class CHARTERCLEARING_API UVillageSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSaveVersion = 2;

	UPROPERTY() int32 SaveVersion = CurrentSaveVersion;
	UPROPERTY() uint32 ChecksumCRC32 = 0;

	// Clock
	UPROPERTY() int32 Year = 1;
	UPROPERTY() int32 SeasonIndex = 0;
	UPROPERTY() int32 DayInSeason = 1;
	UPROPERTY() int32 DayOfYear = 1;
	UPROPERTY() int32 DayTimeMs = 0;
	UPROPERTY() int32 AccumulatorMs = 0;

	// Village counters
	UPROPERTY() int32 Mood = 70;
	UPROPERTY() int32 ConsecutiveZeroMoodDays = 0;
	UPROPERTY() int32 UnlockedTier = 1;
	UPROPERTY() int32 NextBuildingInstanceID = 3;
	UPROPERTY() int32 NextVillagerID = 4;
	UPROPERTY() int32 NextSpawnSpeciesIndex = 0;
	UPROPERTY() bool bHasWonOnce = false;
	UPROPERTY() bool bFirstAssignTutorialShown = false;
	UPROPERTY() int32 CurrentYearFestivalsCompleted = 0;

	// Inventory & progression
	UPROPERTY() TMap<EResourceType, int32> Resources;
	UPROPERTY() TArray<int32> UnlockedRings;
	UPROPERTY() TArray<FName> UnlockedBuildings;
	UPROPERTY() TArray<FName> ActivePolicyIDs;
	UPROPERTY() TArray<FName> CurrentYearSubmittedFestivals;
	UPROPERTY() TArray<FName> MissedFestivalsHistory;
	UPROPERTY() TArray<FName> CompletedTutorials;

	// Entities
	UPROPERTY() TArray<FBuildingSaveData> Buildings;
	UPROPERTY() TArray<FVillagerSaveData> Villagers;

	// Computes deterministic CRC32 over all payload fields (excluding ChecksumCRC32 itself)
	uint32 ComputePayloadCRC32() const;
	bool ValidateIntegrity(FString& OutError) const;
};
