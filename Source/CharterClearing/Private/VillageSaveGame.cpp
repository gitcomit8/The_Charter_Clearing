#include "VillageSaveGame.h"
#include "Serialization/BufferArchive.h"
#include "Misc/Crc.h"

uint32 UVillageSaveGame::ComputePayloadCRC32() const
{
	FBufferArchive Archive;

	int32 Ver = SaveVersion;
	Archive << Ver;

	int32 LocalYear = Year;
	int32 LocalSeason = SeasonIndex;
	int32 LocalDayInSeason = DayInSeason;
	int32 LocalDayOfYear = DayOfYear;
	int32 LocalDayTimeMs = DayTimeMs;
	int32 LocalAccMs = AccumulatorMs;
	Archive << LocalYear << LocalSeason << LocalDayInSeason << LocalDayOfYear << LocalDayTimeMs << LocalAccMs;

	int32 LocalMood = Mood;
	int32 LocalZeroDays = ConsecutiveZeroMoodDays;
	int32 LocalTier = UnlockedTier;
	int32 LocalNextBID = NextBuildingInstanceID;
	int32 LocalNextVID = NextVillagerID;
	int32 LocalNextSp = NextSpawnSpeciesIndex;
	bool LocalWon = bHasWonOnce;
	bool LocalTut = bFirstAssignTutorialShown;
	int32 LocalFestsDone = CurrentYearFestivalsCompleted;
	Archive << LocalMood << LocalZeroDays << LocalTier << LocalNextBID << LocalNextVID << LocalNextSp;
	Archive << LocalWon << LocalTut << LocalFestsDone;

	// Canonical resource order for cross-run determinism
	for (int32 i = 0; i <= static_cast<int32>(EResourceType::Prestige); ++i)
	{
		const EResourceType Key = static_cast<EResourceType>(i);
		int32 Val = 0;
		if (const int32* Found = Resources.Find(Key))
		{
			Val = *Found;
		}
		Archive << Val;
	}

	auto WriteSortedNames = [&Archive](const TArray<FName>& Names)
	{
		TArray<FName> Sorted = Names;
		Sorted.Sort(FNameLexicalLess());
		int32 Count = Sorted.Num();
		Archive << Count;
		for (const FName& N : Sorted)
		{
			FString Str = N.ToString();
			Archive << Str;
		}
	};

	TArray<int32> SortedRings = UnlockedRings;
	SortedRings.Sort();
	int32 RingCount = SortedRings.Num();
	Archive << RingCount;
	for (int32 R : SortedRings)
	{
		Archive << R;
	}

	WriteSortedNames(UnlockedBuildings);
	WriteSortedNames(ActivePolicyIDs);
	WriteSortedNames(CurrentYearSubmittedFestivals);
	WriteSortedNames(MissedFestivalsHistory);
	WriteSortedNames(CompletedTutorials);

	TArray<FBuildingSaveData> SortedBuildings = Buildings;
	SortedBuildings.Sort([](const FBuildingSaveData& A, const FBuildingSaveData& B)
	{
		return A.InstanceID < B.InstanceID;
	});
	int32 BCount = SortedBuildings.Num();
	Archive << BCount;
	for (FBuildingSaveData& B : SortedBuildings)
	{
		FString BidStr = B.BuildingID.ToString();
		uint8 St = static_cast<uint8>(B.State);
		uint8 Sh = static_cast<uint8>(B.ShiftState);
		uint8 Rm = static_cast<uint8>(B.RecipeMode);
		uint8 Bg = static_cast<uint8>(B.StatusBadge);
		Archive << B.InstanceID << BidStr << B.Ring << B.Sector << B.Level << St << B.ProgressMs;
		Archive << B.PaidWoodCost << B.PaidCoinCost << B.PaidUpgradeWood << B.PaidUpgradeCoins;
		Archive << Sh << Rm << B.OutputBufferMilli << Bg;
		int32 WCount = B.AssignedVillagerIDs.Num();
		Archive << WCount;
		for (int32 VID : B.AssignedVillagerIDs)
		{
			Archive << VID;
		}
	}

	TArray<FVillagerSaveData> SortedVillagers = Villagers;
	SortedVillagers.Sort([](const FVillagerSaveData& A, const FVillagerSaveData& B)
	{
		return A.VillagerID < B.VillagerID;
	});
	int32 VCount = SortedVillagers.Num();
	Archive << VCount;
	for (FVillagerSaveData& V : SortedVillagers)
	{
		uint8 Sp = static_cast<uint8>(V.Species);
		Archive << V.VillagerID << Sp << V.bIsHungry << V.AssignedBuildingID << V.CycleProgressMs;
	}

	return FCrc::MemCrc32(Archive.GetData(), Archive.Num());
}

bool UVillageSaveGame::ValidateIntegrity(FString& OutError) const
{
	if (SaveVersion > CurrentSaveVersion)
	{
		OutError = TEXT("Save created by a newer version");
		return false;
	}
	if (SaveVersion != CurrentSaveVersion)
	{
		OutError = TEXT("Unsupported save version");
		return false;
	}
	if (ComputePayloadCRC32() != ChecksumCRC32)
	{
		OutError = TEXT("Checksum mismatch (save corrupted)");
		return false;
	}
	if (SeasonIndex < 0 || SeasonIndex > 3 || DayInSeason < 1 || DayInSeason > 6 || Mood < 0 || Mood > 100)
	{
		OutError = TEXT("Invalid clock or mood state");
		return false;
	}

	// Cross-reference consistency between buildings and villagers
	TMap<int32, const FBuildingSaveData*> BuildingMap;
	for (const FBuildingSaveData& B : Buildings)
	{
		if (B.InstanceID <= 0 || BuildingMap.Contains(B.InstanceID))
		{
			OutError = TEXT("Invalid or duplicate building ID");
			return false;
		}
		BuildingMap.Add(B.InstanceID, &B);
	}

	TMap<int32, const FVillagerSaveData*> VillagerMap;
	for (const FVillagerSaveData& V : Villagers)
	{
		if (V.VillagerID < 0 || VillagerMap.Contains(V.VillagerID))
		{
			OutError = TEXT("Invalid or duplicate villager ID");
			return false;
		}
		VillagerMap.Add(V.VillagerID, &V);
		if (V.AssignedBuildingID != -1)
		{
			const FBuildingSaveData* const* BPtr = BuildingMap.Find(V.AssignedBuildingID);
			if (!BPtr || !(*BPtr)->AssignedVillagerIDs.Contains(V.VillagerID))
			{
				OutError = TEXT("Villager references missing or inconsistent building");
				return false;
			}
		}
	}

	for (const FBuildingSaveData& B : Buildings)
	{
		for (int32 VID : B.AssignedVillagerIDs)
		{
			const FVillagerSaveData* const* VPtr = VillagerMap.Find(VID);
			if (!VPtr || (*VPtr)->AssignedBuildingID != B.InstanceID)
			{
				OutError = TEXT("Building references missing or inconsistent villager");
				return false;
			}
		}
	}

	return true;
}
