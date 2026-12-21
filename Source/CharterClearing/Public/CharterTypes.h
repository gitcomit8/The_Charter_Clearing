#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CharterTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCharterSim, Log, All);

UENUM(BlueprintType)
enum class ESeason : uint8
{
	Spring = 0,
	Summer = 1,
	Autumn = 2,
	Winter = 3
};

UENUM(BlueprintType)
enum class ESpecies : uint8
{
	Bear = 0,
	Fox = 1,
	Owl = 2
};

UENUM(BlueprintType)
enum class EResourceType : uint8
{
	Wood = 0,
	Berries = 1,
	Melons = 2,
	Pumpkins = 3,
	RootVeg = 4,
	Food = 5,
	Crafts = 6,
	Coins = 7,
	Prestige = 8
};

UENUM(BlueprintType, meta = (ScriptName = "BuildingLifecycleState"))
enum class EBuildingState : uint8
{
	Constructing = 0,
	Active = 1,
	Upgrading = 2
};

UENUM(BlueprintType)
enum class EShiftState : uint8
{
	Normal = 0,
	Crunch = 1
};

UENUM(BlueprintType)
enum class ERecipeMode : uint8
{
	Auto = 0,
	SellCrops = 1,
	SellCrafts = 2
};

UENUM(BlueprintType)
enum class EBuildingBadge : uint8
{
	None = 0,
	WaitingForInput = 1,
	StorageFull = 2
};

UENUM(BlueprintType)
enum class ECommandError : uint8
{
	None = 0,
	RingLocked = 1,
	SlotOccupied = 2,
	BuildingLocked = 3,
	InsufficientResources = 4,
	StorageFull = 5,
	InvalidTarget = 6,
	SlotsFull = 7,
	CrunchDisabledLowMood = 8,
	FestivalWindowClosed = 9,
	FestivalAlreadySubmitted = 10,
	PolicyAlreadyChosen = 11
};

UENUM(BlueprintType)
enum class EModalEvent : uint8
{
	None = 0,
	TutorialIntro = 1,
	TutorialControls = 2,
	PolicyTier1 = 3,
	PolicyTier2 = 4,
	PolicyTier3 = 5,
	FestivalWindowOpen = 6,
	SeasonRolloverCard = 7,
	Victory = 8,
	LowMoodWarning = 9
};

// ---------------------------------------------------------------------------
// DataTable Row Definitions (match DataSource/*.csv column names exactly)
// ---------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FRingRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RingIndex = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UnlockTier = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RadiusCm = 760;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 SlotCount = 8;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float AngleStepDeg = 45.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MinNavGapCm = 181;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FResourceRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Category;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 StorageCap = 999;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 StartingQty = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString ColorHex;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FBuildingRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UnlockTier = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 WoodCost = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 CoinCost = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UpgradeWoodCost = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UpgradeCoinCost = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 BuildDurationMs = 10000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UpgradeDurationMs = 12000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 BaseSlotsLv1 = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 BaseSlotsLv2 = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 PopCapLv1 = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 PopCapLv2 = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName DefaultRecipeID;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 FootprintDiameterCm = 400;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FRecipeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BuildingID;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName OutputResource;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 OutputQty = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 CycleMs = 10000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bUsesSeasonalOutput = false;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FRecipeIngredientRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName RecipeID;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ResourceOrAnyCrop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Quantity = 0;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FSpeciesRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BonusBuildingA;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BonusBuildingB;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 BonusYieldBps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoveSpeedMult = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 DailyAssignedMoodBonus = 0;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FPolicyRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Tier = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 PairGroup = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 StallCoinBps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 GlobalYieldBps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 CropYieldBps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ExtraProdSlots = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 GuildTaxPer4Pop = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 NormalShiftMoodBonus = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 FestivalRewardBps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 FestivalCropRefundBps = 0;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FFestivalRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 SeasonIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ReqWood = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ReqCropType;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ReqCropQty = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ReqFood = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ReqCrafts = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ReqCoins = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RewardCoins = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 RewardPrestige = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 MissMoodPenalty = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UnlocksTier = 1;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FSeasonRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 SeasonIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ActiveCrop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString GroundTintHex;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName FestivalID;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText FlavorText;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FMarketTradeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName PayResource;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 PayQty = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ReceiveResource;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ReceiveQty = 0;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FTierRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 TierIndex = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UnlocksRing = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 UpgradeDiscountBps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 GlobalYieldBonusBps = 0;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FTutorialRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName TriggerKey;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText BodyText;
};

// ---------------------------------------------------------------------------
// Authoritative Simulation State Structs
// ---------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FBuildingState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 InstanceID = 0;
	UPROPERTY(BlueprintReadOnly) FName BuildingID;
	UPROPERTY(BlueprintReadOnly) int32 Ring = 1;
	UPROPERTY(BlueprintReadOnly) int32 Sector = 0;
	UPROPERTY(BlueprintReadOnly) int32 Level = 1;
	UPROPERTY(BlueprintReadOnly) EBuildingState State = EBuildingState::Constructing;
	UPROPERTY(BlueprintReadOnly) int32 ProgressMs = 0;
	UPROPERTY(BlueprintReadOnly) int32 PaidWoodCost = 0;
	UPROPERTY(BlueprintReadOnly) int32 PaidCoinCost = 0;
	UPROPERTY(BlueprintReadOnly) int32 PaidUpgradeWood = 0;
	UPROPERTY(BlueprintReadOnly) int32 PaidUpgradeCoins = 0;
	UPROPERTY(BlueprintReadOnly) EShiftState ShiftState = EShiftState::Normal;
	UPROPERTY(BlueprintReadOnly) ERecipeMode RecipeMode = ERecipeMode::Auto;
	UPROPERTY(BlueprintReadOnly) int32 OutputBufferMilli = 0;
	UPROPERTY(BlueprintReadOnly) EBuildingBadge StatusBadge = EBuildingBadge::None;
	UPROPERTY(BlueprintReadOnly) TArray<int32> AssignedVillagerIDs;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FVillagerState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 VillagerID = 0;
	UPROPERTY(BlueprintReadOnly) ESpecies Species = ESpecies::Bear;
	UPROPERTY(BlueprintReadOnly) bool bIsHungry = false;
	UPROPERTY(BlueprintReadOnly) int32 AssignedBuildingID = -1;
	UPROPERTY(BlueprintReadOnly) int32 CycleProgressMs = 0;
};

USTRUCT(BlueprintType)
struct CHARTERCLEARING_API FHUDStateSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 Year = 1;
	UPROPERTY(BlueprintReadOnly) ESeason Season = ESeason::Spring;
	UPROPERTY(BlueprintReadOnly) int32 SeasonDay = 1;
	UPROPERTY(BlueprintReadOnly) int32 DayOfYear = 1;
	UPROPERTY(BlueprintReadOnly) int32 DayTimeMs = 0;
	UPROPERTY(BlueprintReadOnly) int32 SimSpeed = 0;
	UPROPERTY(BlueprintReadOnly) int32 Population = 0;
	UPROPERTY(BlueprintReadOnly) int32 PopCap = 4;
	UPROPERTY(BlueprintReadOnly) int32 Mood = 70;
	UPROPERTY(BlueprintReadOnly) int32 UnlockedTier = 1;
	UPROPERTY(BlueprintReadOnly) TMap<EResourceType, int32> Resources;
};

// ---------------------------------------------------------------------------
// Deterministic Polar Grid Helpers (matches locked DT_Rings.csv radii)
// ---------------------------------------------------------------------------

namespace CharterPolar
{
	inline constexpr int32 NumRings = 3;
	inline constexpr int32 RingRadiiCm[NumRings] = { 760, 1400, 2050 };
	inline constexpr int32 RingSlotCounts[NumRings] = { 8, 12, 16 };
	inline constexpr int32 FootprintDiameterCm = 400;
	inline constexpr int32 CharterTreeClearanceRadiusCm = 450;

	inline bool IsValidSlot(int32 Ring, int32 Sector)
	{
		if (Ring < 1 || Ring > NumRings)
		{
			return false;
		}
		return Sector >= 0 && Sector < RingSlotCounts[Ring - 1];
	}

	inline int32 GetRingRadiusCm(int32 Ring)
	{
		if (Ring < 1 || Ring > NumRings)
		{
			return 0;
		}
		return RingRadiiCm[Ring - 1];
	}

	inline int32 GetRingSlotCount(int32 Ring)
	{
		if (Ring < 1 || Ring > NumRings)
		{
			return 0;
		}
		return RingSlotCounts[Ring - 1];
	}

	inline float GetSectorAngleDeg(int32 Ring, int32 Sector)
	{
		if (!IsValidSlot(Ring, Sector))
		{
			return 0.0f;
		}
		const float StepDeg = 360.0f / static_cast<float>(RingSlotCounts[Ring - 1]);
		return StepDeg * static_cast<float>(Sector);
	}

	inline FTransform GetSlotWorldTransform(int32 Ring, int32 Sector)
	{
		if (!IsValidSlot(Ring, Sector))
		{
			return FTransform::Identity;
		}
		const double Radius = static_cast<double>(RingRadiiCm[Ring - 1]);
		const double AngleDeg = static_cast<double>(GetSectorAngleDeg(Ring, Sector));
		const double AngleRad = FMath::DegreesToRadians(AngleDeg);
		const FVector Location(Radius * FMath::Cos(AngleRad), Radius * FMath::Sin(AngleRad), 0.0);
		const FRotator Rotation(0.0, AngleDeg + 180.0, 0.0);
		return FTransform(Rotation, Location, FVector::OneVector);
	}
}
