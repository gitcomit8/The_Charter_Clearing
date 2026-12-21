#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CharterTypes.h"
#include "VillagePresentationManager.generated.h"

class ABuildingActor;
class AVillagerActor;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;

USTRUCT()
struct FParticleBurstItem
{
	GENERATED_BODY()
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float Age = 0.0f;
	float Lifetime = 0.8f;
	float Scale = 0.2f;
};

UCLASS()
class CHARTERCLEARING_API AVillagePresentationManager : public AActor
{
	GENERATED_BODY()

public:
	AVillagePresentationManager();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Charter|Presentation")
	void SyncAllFromSubsystem();

	void UpdateGhostPreview(FName BuildingID, int32 Ring, int32 Sector, bool bVisible, bool bValid);
	void SetSelectedBuildingID(int32 BuildingInstanceID);
	void SpawnDustBurst(const FVector& Location, int32 Count = 16);
	void SpawnBloomPetals();

	bool FindNearestPolarSlot(const FVector& WorldPoint, int32& OutRing, int32& OutSector) const;
	ABuildingActor* GetBuildingActor(int32 InstanceID) const;

protected:
	void BuildGroundAndSlotMarkers();
	void UpdateSeasonGroundTint(ESeason Season);
	void UpdateSlotMarkerColors();
	void EnsureCharterTree();
	void SyncBuildings();
	void SyncVillagers();
	void UpdateParticles(float DeltaTime);

	UFUNCTION() void HandleBuildingChanged(int32 BuildingInstanceID);
	UFUNCTION() void HandleVillagerChanged(int32 VillagerID);
	UFUNCTION() void HandleSeasonChanged(ESeason NewSeason);
	UFUNCTION() void HandleCharterBloomed();
	UFUNCTION() void HandleFullStateRestored();
	UFUNCTION() void HandleHarvestPop(int32 BuildingInstanceID, EResourceType Resource);

	UPROPERTY() USceneComponent* SceneRoot;
	UPROPERTY() UStaticMeshComponent* GroundDisc;
	UPROPERTY() UStaticMeshComponent* ClearingBorder;
	UPROPERTY() UMaterialInstanceDynamic* GroundMat;
	UPROPERTY() UStaticMeshComponent* GhostMesh;
	UPROPERTY() UMaterialInstanceDynamic* GhostMat;
	UPROPERTY() UInstancedStaticMeshComponent* ParticleISM;

	UPROPERTY() ABuildingActor* CharterTreeActor = nullptr;
	UPROPERTY() TMap<int32, ABuildingActor*> BuildingActors;
	UPROPERTY() TMap<int32, AVillagerActor*> VillagerActors;

	struct FSlotMarker
	{
		int32 Ring = 1;
		int32 Sector = 0;
		UStaticMeshComponent* Comp = nullptr;
		UMaterialInstanceDynamic* Mat = nullptr;
	};
	TArray<FSlotMarker> SlotMarkers;

	TArray<FParticleBurstItem> ActiveParticles;
	bool bBloomParticlesActive = false;
	float BloomSpawnTimer = 0.0f;
	int32 SelectedBuildingID = -1;
};
