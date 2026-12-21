#include "VillageAudioSubsystem.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/World.h"

void UVillageAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadSettings();
}

void UVillageAudioSubsystem::Deinitialize()
{
	if (MusicComp)
	{
		MusicComp->Stop();
		MusicComp = nullptr;
	}
	if (AmbientComp)
	{
		AmbientComp->Stop();
		AmbientComp = nullptr;
	}
	Super::Deinitialize();
}

void UVillageAudioSubsystem::LoadSettings()
{
	if (!GConfig) return;
	GConfig->GetFloat(TEXT("CharterClearing.Audio"), TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
	GConfig->GetFloat(TEXT("CharterClearing.Audio"), TEXT("MusicVolume"),  MusicVolume,  GGameUserSettingsIni);
	GConfig->GetFloat(TEXT("CharterClearing.Audio"), TEXT("SFXVolume"),    SFXVolume,    GGameUserSettingsIni);
	MasterVolume = FMath::Clamp(MasterVolume, 0.0f, 1.0f);
	MusicVolume  = FMath::Clamp(MusicVolume,  0.0f, 1.0f);
	SFXVolume    = FMath::Clamp(SFXVolume,    0.0f, 1.0f);
}

void UVillageAudioSubsystem::SaveSettings() const
{
	if (!GConfig) return;
	GConfig->SetFloat(TEXT("CharterClearing.Audio"), TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
	GConfig->SetFloat(TEXT("CharterClearing.Audio"), TEXT("MusicVolume"),  MusicVolume,  GGameUserSettingsIni);
	GConfig->SetFloat(TEXT("CharterClearing.Audio"), TEXT("SFXVolume"),    SFXVolume,    GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UVillageAudioSubsystem::SetVolumes(float InMaster, float InMusic, float InSFX)
{
	MasterVolume = FMath::Clamp(InMaster, 0.0f, 1.0f);
	MusicVolume  = FMath::Clamp(InMusic,  0.0f, 1.0f);
	SFXVolume    = FMath::Clamp(InSFX,    0.0f, 1.0f);
	UpdateLoopVolumes();
	SaveSettings();
}

void UVillageAudioSubsystem::UpdateLoopVolumes()
{
	if (MusicComp)
	{
		MusicComp->SetVolumeMultiplier(MasterVolume * MusicVolume * 0.35f);
	}
	if (AmbientComp)
	{
		AmbientComp->SetVolumeMultiplier(MasterVolume * MusicVolume * 0.25f);
	}
}

USoundWave* UVillageAudioSubsystem::GetOrLoadSound(FName SoundName)
{
	if (USoundWave** Found = CachedSounds.Find(SoundName))
	{
		return *Found;
	}
	const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), *SoundName.ToString(), *SoundName.ToString());
	USoundWave* Loaded = LoadObject<USoundWave>(nullptr, *Path);
	if (Loaded)
	{
		CachedSounds.Add(SoundName, Loaded);
	}
	return Loaded;
}

void UVillageAudioSubsystem::StartAmbientLoops()
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld()) return;

	if (!MusicComp)
	{
		if (USoundWave* Mus = GetOrLoadSound(TEXT("MUS_VillageLoop")))
		{
			Mus->bLooping = true;
			MusicComp = UGameplayStatics::SpawnSound2D(World, Mus, MasterVolume * MusicVolume * 0.35f, 1.0f, 0.0f, nullptr, true, false);
		}
	}
	if (!AmbientComp)
	{
		if (USoundWave* Amb = GetOrLoadSound(TEXT("AMB_ClearingLoop")))
		{
			Amb->bLooping = true;
			AmbientComp = UGameplayStatics::SpawnSound2D(World, Amb, MasterVolume * MusicVolume * 0.25f, 1.0f, 0.0f, nullptr, true, false);
		}
	}
}

void UVillageAudioSubsystem::PlaySFX(FName SoundName, float BaseVolume)
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld()) return;

	// Throttle harvest pop concurrency (max 3 within 0.25s)
	if (SoundName == TEXT("SFX_Harvest_Pop"))
	{
		const double Now = World->GetTimeSeconds();
		if (Now - LastHarvestPlayTime > 0.25)
		{
			RecentHarvestCount = 0;
			LastHarvestPlayTime = Now;
		}
		if (RecentHarvestCount >= 3)
		{
			return;
		}
		++RecentHarvestCount;
	}

	if (USoundWave* Wave = GetOrLoadSound(SoundName))
	{
		UGameplayStatics::PlaySound2D(World, Wave, MasterVolume * SFXVolume * BaseVolume);
	}
}
