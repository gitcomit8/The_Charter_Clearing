#include "VillagePresentationManager.h"
#include "BuildingActor.h"
#include "VillagerActor.h"
#include "VillageSubsystem.h"
#include "VillageAudioSubsystem.h"
#include "CharterTheme.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

AVillagePresentationManager::AVillagePresentationManager()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	GroundDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundDisc"));
	GroundDisc->SetupAttachment(SceneRoot);
	GroundDisc->SetCollisionProfileName(TEXT("BlockAll"));
	GroundDisc->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));
	GroundDisc->SetRelativeScale3D(FVector(66.0f, 66.0f, 0.2f)); // ~3300cm radius

	ClearingBorder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ClearingBorder"));
	ClearingBorder->SetupAttachment(SceneRoot);
	ClearingBorder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ClearingBorder->SetRelativeLocation(FVector(0.0f, 0.0f, -18.0f));
	ClearingBorder->SetRelativeScale3D(FVector(74.0f, 74.0f, 0.18f));

	GhostMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GhostMesh"));
	GhostMesh->SetupAttachment(SceneRoot);
	GhostMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GhostMesh->SetCastShadow(false);
	GhostMesh->SetRelativeScale3D(FVector(3.4f, 3.4f, 1.4f));
	GhostMesh->SetVisibility(false);

	ParticleISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ParticleISM"));
	ParticleISM->SetupAttachment(SceneRoot);
	ParticleISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ParticleISM->SetCastShadow(false);
}

void AVillagePresentationManager::BeginPlay()
{
	Super::BeginPlay();

	BuildGroundAndSlotMarkers();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UVillageSubsystem* Sub = GI->GetSubsystem<UVillageSubsystem>())
		{
			Sub->OnBuildingChanged.AddDynamic(this, &AVillagePresentationManager::HandleBuildingChanged);
			Sub->OnVillagerChanged.AddDynamic(this, &AVillagePresentationManager::HandleVillagerChanged);
			Sub->OnSeasonChanged.AddDynamic(this, &AVillagePresentationManager::HandleSeasonChanged);
			Sub->OnCharterBloomed.AddDynamic(this, &AVillagePresentationManager::HandleCharterBloomed);
			Sub->OnFullStateRestored.AddDynamic(this, &AVillagePresentationManager::HandleFullStateRestored);
			Sub->OnHarvestPop.AddDynamic(this, &AVillagePresentationManager::HandleHarvestPop);
		}
		if (UVillageAudioSubsystem* Audio = GI->GetSubsystem<UVillageAudioSubsystem>())
		{
			Audio->StartAmbientLoops();
		}
	}

	SyncAllFromSubsystem();
}

void AVillagePresentationManager::BuildGroundAndSlotMarkers()
{
	UStaticMesh* CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterial* BaseMat = LoadObject<UMaterial>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	if (CylMesh && GroundDisc) GroundDisc->SetStaticMesh(CylMesh);
	if (CylMesh && ClearingBorder) ClearingBorder->SetStaticMesh(CylMesh);
	if (CubeMesh && GhostMesh) GhostMesh->SetStaticMesh(CubeMesh);
	if (SphereMesh && ParticleISM)
	{
		ParticleISM->SetStaticMesh(SphereMesh);
		if (BaseMat)
		{
			UMaterialInstanceDynamic* PM = UMaterialInstanceDynamic::Create(BaseMat, this);
			PM->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.98f, 0.85f, 0.68f));
			ParticleISM->SetMaterial(0, PM);
		}
	}

	if (BaseMat)
	{
		GroundMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		GroundMat->SetVectorParameterValue(TEXT("Color"), CharterTheme::SeasonGroundColor(0));
		GroundDisc->SetMaterial(0, GroundMat);

		UMaterialInstanceDynamic* BorderMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		BorderMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.24f, 0.36f, 0.24f));
		ClearingBorder->SetMaterial(0, BorderMat);

		GhostMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		GhostMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.20f, 0.85f, 0.40f));
		GhostMesh->SetMaterial(0, GhostMat);
	}

	// Build 36 polar slot ring pads (8 + 12 + 16)
	for (int32 Ring = 1; Ring <= CharterPolar::NumRings; ++Ring)
	{
		const int32 Count = CharterPolar::GetRingSlotCount(Ring);
		for (int32 Sector = 0; Sector < Count; ++Sector)
		{
			const FTransform T = CharterPolar::GetSlotWorldTransform(Ring, Sector);
			UStaticMeshComponent* Pad = NewObject<UStaticMeshComponent>(this);
			Pad->SetupAttachment(SceneRoot);
			if (CylMesh) Pad->SetStaticMesh(CylMesh);
			Pad->SetWorldLocation(T.GetLocation() + FVector(0.0f, 0.0f, 1.5f));
			Pad->SetRelativeScale3D(FVector(3.8f, 3.8f, 0.03f));
			Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Pad->SetCastShadow(false);

			UMaterialInstanceDynamic* Mat = BaseMat ? UMaterialInstanceDynamic::Create(BaseMat, this) : nullptr;
			if (Mat)
			{
				Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.72f, 0.62f));
				Pad->SetMaterial(0, Mat);
			}
			Pad->RegisterComponent();

			FSlotMarker Marker;
			Marker.Ring = Ring;
			Marker.Sector = Sector;
			Marker.Comp = Pad;
			Marker.Mat = Mat;
			SlotMarkers.Add(Marker);
		}
	}

	// Subtle cozy perimeter woodland trees outside Ring 3 so the clearing feels alive
	if (UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")))
	{
		UMaterialInstanceDynamic* PineMat = BaseMat ? UMaterialInstanceDynamic::Create(BaseMat, this) : nullptr;
		UMaterialInstanceDynamic* TrunkMat = BaseMat ? UMaterialInstanceDynamic::Create(BaseMat, this) : nullptr;
		if (PineMat) PineMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.36f, 0.22f));
		if (TrunkMat) TrunkMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.32f, 0.21f, 0.13f));

		for (int32 i = 0; i < 24; ++i)
		{
			const float Angle = (360.0f / 24.0f) * i;
			const float Dist = 2650.0f + ((i % 3) * 180.0f);
			const float Rad = FMath::DegreesToRadians(Angle);
			const FVector BasePos(FMath::Cos(Rad) * Dist, FMath::Sin(Rad) * Dist, 0.0f);
			const float HScale = 1.0f + (i % 4) * 0.22f;

			UStaticMeshComponent* Trunk = NewObject<UStaticMeshComponent>(this);
			Trunk->SetupAttachment(SceneRoot);
			if (CylMesh) Trunk->SetStaticMesh(CylMesh);
			Trunk->SetWorldLocation(BasePos + FVector(0, 0, 75.0f * HScale));
			Trunk->SetRelativeScale3D(FVector(0.55f, 0.55f, 1.5f * HScale));
			Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			if (TrunkMat) Trunk->SetMaterial(0, TrunkMat);
			Trunk->RegisterComponent();

			UStaticMeshComponent* Foliage = NewObject<UStaticMeshComponent>(this);
			Foliage->SetupAttachment(SceneRoot);
			Foliage->SetStaticMesh(Cone);
			Foliage->SetWorldLocation(BasePos + FVector(0, 0, 260.0f * HScale));
			Foliage->SetRelativeScale3D(FVector(2.2f * HScale, 2.2f * HScale, 3.6f * HScale));
			Foliage->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			if (PineMat) Foliage->SetMaterial(0, PineMat);
			Foliage->RegisterComponent();
		}
	}
}

void AVillagePresentationManager::EnsureCharterTree()
{
	UWorld* World = GetWorld();
	if (!World) return;

	bool bBloomed = false;
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UVillageSubsystem* Sub = GI->GetSubsystem<UVillageSubsystem>())
		{
			bBloomed = Sub->HasWonOnce();
		}
	}

	if (!CharterTreeActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CharterTreeActor = World->SpawnActor<ABuildingActor>(ABuildingActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (CharterTreeActor)
		{
			CharterTreeActor->ConfigureAsCharterTree(bBloomed);
		}
	}
	else
	{
		CharterTreeActor->SetCharterBloomed(bBloomed);
	}
	bBloomParticlesActive = bBloomed;
}

void AVillagePresentationManager::SyncAllFromSubsystem()
{
	EnsureCharterTree();
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UVillageSubsystem* Sub = GI->GetSubsystem<UVillageSubsystem>())
		{
			UpdateSeasonGroundTint(Sub->GetSeason());
		}
	}
	UpdateSlotMarkerColors();
	SyncBuildings();
	SyncVillagers();
}

void AVillagePresentationManager::UpdateSeasonGroundTint(ESeason Season)
{
	if (GroundMat)
	{
		GroundMat->SetVectorParameterValue(TEXT("Color"), CharterTheme::SeasonGroundColor(static_cast<int32>(Season)));
	}
}

void AVillagePresentationManager::UpdateSlotMarkerColors()
{
	UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr;
	if (!Sub) return;

	for (const FSlotMarker& M : SlotMarkers)
	{
		if (!M.Mat) continue;
		const bool bUnlocked = Sub->IsRingUnlocked(M.Ring);
		const bool bOccupied = Sub->IsSlotOccupied(M.Ring, M.Sector);
		if (bOccupied)
		{
			M.Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.32f, 0.30f, 0.27f));
		}
		else if (bUnlocked)
		{
			M.Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.86f, 0.80f, 0.66f));
		}
		else
		{
			M.Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.45f, 0.44f, 0.42f));
		}
	}
}

void AVillagePresentationManager::SyncBuildings()
{
	UWorld* World = GetWorld();
	UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr;
	if (!World || !Sub) return;

	TSet<int32> LiveIDs;
	for (const FBuildingState& B : Sub->GetBuildings())
	{
		LiveIDs.Add(B.InstanceID);
		ABuildingActor** ExistingPtr = BuildingActors.Find(B.InstanceID);
		ABuildingActor* Actor = ExistingPtr ? *ExistingPtr : nullptr;
		if (!Actor)
		{
			const FTransform T = CharterPolar::GetSlotWorldTransform(B.Ring, B.Sector);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Actor = World->SpawnActor<ABuildingActor>(ABuildingActor::StaticClass(), T, Params);
			if (Actor)
			{
				BuildingActors.Add(B.InstanceID, Actor);
				SpawnDustBurst(T.GetLocation() + FVector(0, 0, 20), 14);
			}
		}
		if (Actor)
		{
			Actor->ConfigureFromState(B, Sub->GetSeason());
			Actor->SetHighlight(B.InstanceID == SelectedBuildingID);
		}
	}

	// Remove demolished/cancelled building actors
	TArray<int32> ToRemove;
	for (const auto& Pair : BuildingActors)
	{
		if (!LiveIDs.Contains(Pair.Key))
		{
			if (Pair.Value)
			{
				SpawnDustBurst(Pair.Value->GetActorLocation() + FVector(0, 0, 20), 16);
				Pair.Value->Destroy();
			}
			ToRemove.Add(Pair.Key);
		}
	}
	for (int32 ID : ToRemove)
	{
		BuildingActors.Remove(ID);
		if (SelectedBuildingID == ID) SelectedBuildingID = -1;
	}
}

void AVillagePresentationManager::SyncVillagers()
{
	UWorld* World = GetWorld();
	UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr;
	if (!World || !Sub) return;

	TSet<int32> LiveIDs;
	for (const FVillagerState& V : Sub->GetVillagers())
	{
		LiveIDs.Add(V.VillagerID);
		AVillagerActor** ExistingPtr = VillagerActors.Find(V.VillagerID);
		AVillagerActor* Actor = ExistingPtr ? *ExistingPtr : nullptr;
		if (!Actor)
		{
			const float SpawnAngle = V.VillagerID * 55.0f;
			const float Rad = FMath::DegreesToRadians(SpawnAngle);
			const FVector SpawnLoc(FMath::Cos(Rad) * 340.0f, FMath::Sin(Rad) * 340.0f, 65.0f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Actor = World->SpawnActor<AVillagerActor>(AVillagerActor::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params);
			if (Actor)
			{
				Actor->ConfigureSpecies(V.VillagerID, V.Species);
				VillagerActors.Add(V.VillagerID, Actor);
			}
		}

		if (Actor)
		{
			Actor->SetHungryIndicator(V.bIsHungry);
			if (V.AssignedBuildingID > 0)
			{
				if (ABuildingActor* BA = GetBuildingActor(V.AssignedBuildingID))
				{
					FBuildingState BS;
					int32 SlotIdx = 0;
					if (Sub->GetBuildingByID(V.AssignedBuildingID, BS))
					{
						SlotIdx = FMath::Max(0, BS.AssignedVillagerIDs.IndexOfByKey(V.VillagerID));
					}
					Actor->SetMoveTarget(BA->GetWorkApproachLocation(SlotIdx), true);
				}
			}
			else
			{
				const float IdleAngle = V.VillagerID * 67.0f;
				const float Rad = FMath::DegreesToRadians(IdleAngle);
				Actor->SetMoveTarget(FVector(FMath::Cos(Rad) * 360.0f, FMath::Sin(Rad) * 360.0f, 65.0f), false);
			}
		}
	}

	TArray<int32> ToRemove;
	for (const auto& Pair : VillagerActors)
	{
		if (!LiveIDs.Contains(Pair.Key))
		{
			if (Pair.Value) Pair.Value->Destroy();
			ToRemove.Add(Pair.Key);
		}
	}
	for (int32 ID : ToRemove) VillagerActors.Remove(ID);
}

void AVillagePresentationManager::UpdateGhostPreview(FName BuildingID, int32 Ring, int32 Sector, bool bVisible, bool bValid)
{
	if (!GhostMesh) return;
	if (!bVisible || !CharterPolar::IsValidSlot(Ring, Sector))
	{
		GhostMesh->SetVisibility(false);
		return;
	}
	const FTransform T = CharterPolar::GetSlotWorldTransform(Ring, Sector);
	GhostMesh->SetWorldLocation(T.GetLocation() + FVector(0, 0, 72.0f));
	GhostMesh->SetWorldRotation(T.Rotator());
	GhostMesh->SetVisibility(true);
	if (GhostMat)
	{
		GhostMat->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.20f, 0.85f, 0.40f) : FLinearColor(0.88f, 0.22f, 0.20f));
	}
}

void AVillagePresentationManager::SetSelectedBuildingID(int32 BuildingInstanceID)
{
	SelectedBuildingID = BuildingInstanceID;
	for (const auto& Pair : BuildingActors)
	{
		if (Pair.Value)
		{
			Pair.Value->SetHighlight(Pair.Key == SelectedBuildingID);
		}
	}
}

bool AVillagePresentationManager::FindNearestPolarSlot(const FVector& WorldPoint, int32& OutRing, int32& OutSector) const
{
	float BestDistSq = FMath::Square(320.0f); // snap radius
	bool bFound = false;
	for (int32 Ring = 1; Ring <= CharterPolar::NumRings; ++Ring)
	{
		const int32 Count = CharterPolar::GetRingSlotCount(Ring);
		for (int32 Sector = 0; Sector < Count; ++Sector)
		{
			const FVector SlotLoc = CharterPolar::GetSlotWorldTransform(Ring, Sector).GetLocation();
			const float DistSq = FVector::DistSquaredXY(WorldPoint, SlotLoc);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				OutRing = Ring;
				OutSector = Sector;
				bFound = true;
			}
		}
	}
	return bFound;
}

ABuildingActor* AVillagePresentationManager::GetBuildingActor(int32 InstanceID) const
{
	if (ABuildingActor* const* Found = BuildingActors.Find(InstanceID))
	{
		return *Found;
	}
	return nullptr;
}

void AVillagePresentationManager::SpawnDustBurst(const FVector& Location, int32 Count)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = (360.0f / FMath::Max(1, Count)) * i;
		const float Rad = FMath::DegreesToRadians(Angle);
		FParticleBurstItem P;
		P.Position = Location;
		P.Velocity = FVector(FMath::Cos(Rad) * 140.0f, FMath::Sin(Rad) * 140.0f, 110.0f + (i % 3) * 35.0f);
		P.Age = 0.0f;
		P.Lifetime = 0.55f;
		P.Scale = 0.24f;
		ActiveParticles.Add(P);
	}
}

void AVillagePresentationManager::SpawnBloomPetals()
{
	bBloomParticlesActive = true;
	SpawnDustBurst(FVector(0, 0, 380.0f), 28);
}

void AVillagePresentationManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateParticles(DeltaTime);
}

void AVillagePresentationManager::UpdateParticles(float DeltaTime)
{
	if (bBloomParticlesActive)
	{
		BloomSpawnTimer += DeltaTime;
		if (BloomSpawnTimer >= 0.08f) // ~12 petals/sec
		{
			BloomSpawnTimer = 0.0f;
			const float Angle = FMath::Fmod(GetWorld() ? GetWorld()->GetTimeSeconds() * 137.5 : 0.0, 360.0);
			const float Rad = FMath::DegreesToRadians(Angle);
			FParticleBurstItem P;
			P.Position = FVector(FMath::Cos(Rad) * 160.0f, FMath::Sin(Rad) * 160.0f, 520.0f);
			P.Velocity = FVector(FMath::Cos(Rad) * 35.0f, FMath::Sin(Rad) * 35.0f, -95.0f);
			P.Age = 0.0f;
			P.Lifetime = 3.2f;
			P.Scale = 0.16f;
			ActiveParticles.Add(P);
		}
	}

	if (!ParticleISM) return;
	ParticleISM->ClearInstances();

	for (int32 i = ActiveParticles.Num() - 1; i >= 0; --i)
	{
		FParticleBurstItem& P = ActiveParticles[i];
		P.Age += DeltaTime;
		if (P.Age >= P.Lifetime)
		{
			ActiveParticles.RemoveAtSwap(i);
			continue;
		}
		P.Position += P.Velocity * DeltaTime;
		P.Velocity.Z -= 180.0f * DeltaTime;
		const float Alpha = 1.0f - (P.Age / P.Lifetime);
		const FTransform T(FRotator::ZeroRotator, P.Position, FVector(P.Scale * Alpha));
		ParticleISM->AddInstance(T);
	}
}

void AVillagePresentationManager::HandleBuildingChanged(int32 BuildingInstanceID)
{
	SyncBuildings();
	UpdateSlotMarkerColors();
	SyncVillagers();
	if (UVillageAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageAudioSubsystem>() : nullptr)
	{
		Audio->PlaySFX(TEXT("SFX_Build_Place"), 0.65f);
	}
}

void AVillagePresentationManager::HandleVillagerChanged(int32 VillagerID)
{
	SyncVillagers();
}

void AVillagePresentationManager::HandleSeasonChanged(ESeason NewSeason)
{
	UpdateSeasonGroundTint(NewSeason);
	SyncBuildings();
	if (UVillageAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageAudioSubsystem>() : nullptr)
	{
		Audio->PlaySFX(TEXT("SFX_Season_Bell"), 0.80f);
	}
}

void AVillagePresentationManager::HandleCharterBloomed()
{
	EnsureCharterTree();
	SpawnBloomPetals();
	if (UVillageAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageAudioSubsystem>() : nullptr)
	{
		Audio->PlaySFX(TEXT("SFX_Charter_Bloom"), 0.90f);
	}
}

void AVillagePresentationManager::HandleFullStateRestored()
{
	SyncAllFromSubsystem();
}

void AVillagePresentationManager::HandleHarvestPop(int32 BuildingInstanceID, EResourceType Resource)
{
	if (ABuildingActor* BA = GetBuildingActor(BuildingInstanceID))
	{
		SpawnDustBurst(BA->GetActorLocation() + FVector(0, 0, 120.0f), 6);
	}
	if (UVillageAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageAudioSubsystem>() : nullptr)
	{
		Audio->PlaySFX(TEXT("SFX_Harvest_Pop"), 0.35f);
	}
}
