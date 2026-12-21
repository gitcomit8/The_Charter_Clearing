#include "VillagerActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AIController.h"
#include "NavigationSystem.h"

AVillagerActor::AVillagerActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// Never body-block other villagers (REQ-TECH-05)
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 60.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 420.0f, 0.0f);
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	HungryDot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HungryDot"));
	HungryDot->SetupAttachment(RootComponent);
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		HungryDot->SetStaticMesh(Sphere);
	}
	HungryDot->SetRelativeLocation(FVector(0.0f, 0.0f, 118.0f));
	HungryDot->SetRelativeScale3D(FVector(0.24f));
	HungryDot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HungryDot->SetCastShadow(false);
	HungryDot->SetVisibility(false);
}

UMaterialInstanceDynamic* AVillagerActor::MakeColorMat(const FLinearColor& Color)
{
	static UMaterial* BaseMat = nullptr;
	if (!BaseMat)
	{
		BaseMat = LoadObject<UMaterial>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!BaseMat) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return MID;
}

UStaticMeshComponent* AVillagerActor::AddBodyPart(const TCHAR* ShapePath, const FVector& RelLoc, const FRotator& RelRot,
	const FVector& RelScale, const FLinearColor& Color)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetupAttachment(RootComponent);
	if (UStaticMesh* ShapeMesh = LoadObject<UStaticMesh>(nullptr, ShapePath))
	{
		Comp->SetStaticMesh(ShapeMesh);
	}
	Comp->SetRelativeLocation(RelLoc);
	Comp->SetRelativeRotation(RelRot);
	Comp->SetRelativeScale3D(RelScale);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCastShadow(true);
	if (UMaterialInstanceDynamic* MID = MakeColorMat(Color))
	{
		Comp->SetMaterial(0, MID);
	}
	Comp->RegisterComponent();
	BodyParts.Add(Comp);
	return Comp;
}

void AVillagerActor::ConfigureSpecies(int32 InVillagerID, ESpecies InSpecies)
{
	VillagerID = InVillagerID;
	Species = InSpecies;

	for (UStaticMeshComponent* Part : BodyParts)
	{
		if (Part) Part->DestroyComponent();
	}
	BodyParts.Empty();

	if (HungryDot)
	{
		HungryDot->SetMaterial(0, MakeColorMat(FLinearColor(0.88f, 0.25f, 0.22f)));
	}

	if (Species == ESpecies::Bear)
	{
		// Bear: broad brown silhouette (H ~130cm), 0.85x speed
		const FLinearColor Fur(0.45f, 0.29f, 0.17f);
		const FLinearColor Snout(0.76f, 0.60f, 0.44f);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, -4), FRotator::ZeroRotator, FVector(0.85f, 0.82f, 0.96f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 52), FRotator::ZeroRotator, FVector(0.68f, 0.68f, 0.62f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(28, 0, 48), FRotator::ZeroRotator, FVector(0.28f, 0.28f, 0.24f), Snout);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, -24, 80), FRotator::ZeroRotator, FVector(0.22f, 0.22f, 0.22f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 24, 80), FRotator::ZeroRotator, FVector(0.22f, 0.22f, 0.22f), Fur);
		BaseMoveSpeed = 240.0f * 0.85f;
	}
	else if (Species == ESpecies::Fox)
	{
		// Fox: nimble orange silhouette with tall ears & tail (H ~100cm), 1.25x speed
		const FLinearColor Fur(0.88f, 0.42f, 0.16f);
		const FLinearColor Cream(0.96f, 0.90f, 0.80f);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, -10), FRotator::ZeroRotator, FVector(0.58f, 0.56f, 0.72f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 34), FRotator::ZeroRotator, FVector(0.52f, 0.52f, 0.48f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0, -18, 62), FRotator(0, 0, -12), FVector(0.20f, 0.20f, 0.36f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0, 18, 62), FRotator(0, 0, 12), FVector(0.20f, 0.20f, 0.36f), Fur);
		AddBodyPart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(-34, 0, -6), FRotator(55, 0, 0), FVector(0.28f, 0.28f, 0.65f), Cream);
		BaseMoveSpeed = 240.0f * 1.25f;
	}
	else
	{
		// Owl: round cream/tan silhouette (H ~105cm), 1.00x speed
		const FLinearColor Body(0.82f, 0.75f, 0.63f);
		const FLinearColor Wing(0.52f, 0.43f, 0.34f);
		const FLinearColor Beak(0.92f, 0.68f, 0.20f);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, -6), FRotator::ZeroRotator, FVector(0.66f, 0.66f, 0.78f), Body);
		AddBodyPart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 38), FRotator::ZeroRotator, FVector(0.58f, 0.58f, 0.54f), Wing);
		AddBodyPart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(28, 0, 38), FRotator(-90, 0, 0), FVector(0.16f, 0.16f, 0.26f), Beak);
		BaseMoveSpeed = 240.0f;
	}

	GetCharacterMovement()->MaxWalkSpeed = BaseMoveSpeed;
}

void AVillagerActor::SetMoveTarget(const FVector& WorldTarget, bool bWorking)
{
	CurrentTarget = FVector(WorldTarget.X, WorldTarget.Y, GetActorLocation().Z);
	bHasTarget = true;
	bIsWorking = bWorking;

	// Presentation-only movement: try NavMesh AIController, fallback smoothly if NavMesh absent (AT-076)
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	AAIController* AIC = Cast<AAIController>(GetController());
	if (NavSys && AIC && NavSys->GetDefaultNavDataInstance() != nullptr)
	{
		AIC->MoveToLocation(CurrentTarget, 35.0f, false);
	}
}

void AVillagerActor::SetHungryIndicator(bool bHungry)
{
	if (HungryDot)
	{
		HungryDot->SetVisibility(bHungry);
	}
}

void AVillagerActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bHasTarget)
	{
		return;
	}

	const FVector Pos = GetActorLocation();
	const FVector ToTarget(CurrentTarget.X - Pos.X, CurrentTarget.Y - Pos.Y, 0.0f);
	const float Dist = ToTarget.Size();

	// Fallback direct slide when NavMesh isn't built (never affects authoritative sim!)
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const bool bHasNav = (NavSys && NavSys->GetDefaultNavDataInstance() != nullptr && GetController() != nullptr);
	if (!bHasNav && Dist > 24.0f)
	{
		const FVector Step = ToTarget.GetSafeNormal() * FMath::Min(Dist, BaseMoveSpeed * DeltaTime);
		SetActorLocation(Pos + Step);
		SetActorRotation(ToTarget.Rotation());
	}

	// Cozy gentle working bob animation
	if (Dist <= 80.0f && bIsWorking)
	{
		BobTimer += DeltaTime * 5.5f;
		const float Bob = FMath::Sin(BobTimer) * 4.0f;
		if (BodyParts.Num() > 0 && BodyParts[0])
		{
			FVector BaseLoc = BodyParts[0]->GetRelativeLocation();
			BaseLoc.Z = ((Species == ESpecies::Bear) ? -4.0f : (Species == ESpecies::Fox ? -10.0f : -6.0f)) + Bob;
			BodyParts[0]->SetRelativeLocation(BaseLoc);
		}
	}
}
