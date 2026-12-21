#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CharterTypes.h"
#include "VillageAudioSubsystem.generated.h"

class USoundWave;
class UAudioComponent;

UCLASS()
class CHARTERCLEARING_API UVillageAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "Charter|Audio")
	void StartAmbientLoops();

	UFUNCTION(BlueprintCallable, Category = "Charter|Audio")
	void PlaySFX(FName SoundName, float BaseVolume = 0.7f);

	UFUNCTION(BlueprintCallable, Category = "Charter|Audio")
	void SetVolumes(float InMaster, float InMusic, float InSFX);

	UFUNCTION(BlueprintPure, Category = "Charter|Audio")
	float GetMasterVolume() const { return MasterVolume; }

	UFUNCTION(BlueprintPure, Category = "Charter|Audio")
	float GetMusicVolume() const { return MusicVolume; }

	UFUNCTION(BlueprintPure, Category = "Charter|Audio")
	float GetSFXVolume() const { return SFXVolume; }

private:
	void LoadSettings();
	void SaveSettings() const;
	void UpdateLoopVolumes();
	USoundWave* GetOrLoadSound(FName SoundName);

	UPROPERTY() TMap<FName, USoundWave*> CachedSounds;
	UPROPERTY() UAudioComponent* MusicComp = nullptr;
	UPROPERTY() UAudioComponent* AmbientComp = nullptr;

	float MasterVolume = 0.85f;
	float MusicVolume = 0.45f;
	float SFXVolume = 0.80f;
	double LastHarvestPlayTime = -10.0;
	int32 RecentHarvestCount = 0;
};
