#include "BuildingActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

ABuildingActor::ABuildingActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	// Fixed 400cm footprint diameter (200cm radius) blocks NavMesh cleanly at both Lv1 and Lv2
	FixedCollision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("FixedCollision"));
	FixedCollision->SetupAttachment(SceneRoot);
	FixedCollision->InitCapsuleSize(200.0f, 200.0f);
	FixedCollision->SetRelativeLocation(FVector(0.0f, 0.0f, 100.0f));
	FixedCollision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	FixedCollision->SetCanEverAffectNavigation(true);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(SceneRoot);

	SelectionRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SelectionRing"));
	SelectionRing->SetupAttachment(SceneRoot);
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		SelectionRing->SetStaticMesh(Cyl);
	}
	SelectionRing->SetRelativeLocation(FVector(0.0f, 0.0f, 4.0f));
	SelectionRing->SetRelativeScale3D(FVector(4.4f, 4.4f, 0.04f));
	SelectionRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SelectionRing->SetCastShadow(false);
	SelectionRing->SetVisibility(false);
	SelectionRing->SetMaterial(0, MakeColorMat(FLinearColor(0.95f, 0.82f, 0.28f), 0.35f));
}

UMaterialInstanceDynamic* ABuildingActor::MakeColorMat(const FLinearColor& Color, float Roughness)
{
	static UMaterial* BaseMat = nullptr;
	if (!BaseMat)
	{
		BaseMat = LoadObject<UMaterial>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!BaseMat)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return MID;
}

void ABuildingActor::ClearVisualParts()
{
	for (UStaticMeshComponent* Comp : VisualParts)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	VisualParts.Empty();
}

UStaticMeshComponent* ABuildingActor::AddShapePart(const TCHAR* ShapePath, const FVector& RelLoc, const FRotator& RelRot,
	const FVector& RelScale, const FLinearColor& Color, bool bAllowCollision)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetupAttachment(VisualRoot);
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, ShapePath))
	{
		Comp->SetStaticMesh(Mesh);
	}
	Comp->SetRelativeLocation(RelLoc);
	Comp->SetRelativeRotation(RelRot);
	Comp->SetRelativeScale3D(RelScale);
	Comp->SetCollisionEnabled(bAllowCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	Comp->SetCollisionResponseToAllChannels(bAllowCollision ? ECR_Block : ECR_Ignore);
	Comp->SetCastShadow(true);
	if (UMaterialInstanceDynamic* MID = MakeColorMat(Color))
	{
		Comp->SetMaterial(0, MID);
	}
	Comp->RegisterComponent();
	VisualParts.Add(Comp);
	return Comp;
}

void ABuildingActor::ConfigureAsCharterTree(bool bBloomed)
{
	bIsCharterTree = true;
	bCharterBloomed = bBloomed;
	InstanceID = 0;
	BuildingID = TEXT("CharterTree");
	FixedCollision->InitCapsuleSize(225.0f, 300.0f);
	SelectionRing->SetVisibility(false);
	BuildCharterTreeMesh(bBloomed);
}

void ABuildingActor::SetCharterBloomed(bool bBloomed)
{
	if (bIsCharterTree && bCharterBloomed != bBloomed)
	{
		bCharterBloomed = bBloomed;
		BuildCharterTreeMesh(bBloomed);
	}
}

void ABuildingActor::SetHighlight(bool bSelected)
{
	if (SelectionRing)
	{
		SelectionRing->SetVisibility(bSelected);
	}
}

FVector ABuildingActor::GetWorkApproachLocation(int32 WorkerSlotIndex) const
{
	// Stand right in front of the building (facing Charter Tree) so villagers never clip inside collision
	const FVector Forward = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	const float SideOffset = (WorkerSlotIndex - 0.5f) * 90.0f;
	return GetActorLocation() + Forward * 270.0f + Right * SideOffset;
}

void ABuildingActor::ConfigureFromState(const FBuildingState& State, ESeason CurrentSeason)
{
	const bool bNeedsRebuild = (InstanceID != State.InstanceID)
		|| (BuildingID != State.BuildingID)
		|| (CachedState != State.State)
		|| (CachedLevel != State.Level)
		|| (State.BuildingID == TEXT("CropPlot") && CachedSeason != CurrentSeason);

	InstanceID = State.InstanceID;
	BuildingID = State.BuildingID;
	CachedState = State.State;
	CachedLevel = State.Level;
	CachedSeason = CurrentSeason;

	if (!bNeedsRebuild)
	{
		return;
	}

	// Visual Lv2 scale = 1.10x while collision stays fixed at 400cm diameter
	const float Scale = (State.Level >= 2 && State.State != EBuildingState::Constructing) ? 1.10f : 1.0f;
	VisualRoot->SetRelativeScale3D(FVector(Scale));

	if (State.State == EBuildingState::Constructing)
	{
		BuildConstructionScaffold();
		return;
	}

	if (State.BuildingID == TEXT("Burrow"))        BuildBurrowMesh();
	else if (State.BuildingID == TEXT("CropPlot")) BuildCropPlotMesh(CurrentSeason);
	else if (State.BuildingID == TEXT("LumberYard")) BuildLumberYardMesh();
	else if (State.BuildingID == TEXT("Kitchen"))  BuildKitchenMesh();
	else if (State.BuildingID == TEXT("Workshop")) BuildWorkshopMesh();
	else if (State.BuildingID == TEXT("FestivalStall")) BuildFestivalStallMesh();
	else BuildConstructionScaffold();
}

void ABuildingActor::BuildCharterTreeMesh(bool bBloomed)
{
	ClearVisualParts();
	const FLinearColor Bark(0.32f, 0.21f, 0.13f);
	const FLinearColor Moss(0.28f, 0.52f, 0.30f);

	// Stone dais base
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0, 0, 14), FRotator::ZeroRotator,
		FVector(4.4f, 4.4f, 0.28f), FLinearColor(0.58f, 0.55f, 0.49f), true);
	// Trunk
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(0, 0, 210), FRotator::ZeroRotator,
		FVector(1.5f, 1.5f, 4.0f), Bark, true);
	// 3 roots
	for (int32 i = 0; i < 3; ++i)
	{
		const float Yaw = i * 120.0f;
		const FRotator Rot(0.0f, Yaw, 25.0f);
		const FVector Offset = FRotator(0.0f, Yaw, 0.0f).RotateVector(FVector(105.0f, 0.0f, 45.0f));
		AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), Offset, Rot, FVector(0.55f, 0.55f, 1.3f), Bark);
	}

	if (!bBloomed)
	{
		// Dormant bare twigs
		AddShapePart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(55, 0, 400), FRotator(0, 0, -28), FVector(0.6f, 0.6f, 2.2f), Bark);
		AddShapePart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(-45, 55, 390), FRotator(22, 0, 20), FVector(0.55f, 0.55f, 2.0f), Bark);
		AddShapePart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(-30, -50, 410), FRotator(-24, 0, 15), FVector(0.5f, 0.5f, 1.9f), Bark);
		AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 430), FRotator::ZeroRotator, FVector(1.1f, 1.1f, 0.7f), Moss);
	}
	else
	{
		// Full Bloom canopy (pastel spring greens + blossom pinks + warm glow crown)
		const FLinearColor LeafA(0.45f, 0.78f, 0.52f);
		const FLinearColor BlossomPink(0.95f, 0.66f, 0.78f);
		const FLinearColor BlossomGold(0.98f, 0.87f, 0.52f);
		AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 470), FRotator::ZeroRotator, FVector(3.2f, 3.2f, 2.6f), LeafA);
		AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(110, 60, 420), FRotator::ZeroRotator, FVector(2.0f, 2.0f, 1.7f), BlossomPink);
		AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(-110, 50, 430), FRotator::ZeroRotator, FVector(2.1f, 2.1f, 1.8f), BlossomPink);
		AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, -110, 440), FRotator::ZeroRotator, FVector(2.2f, 2.2f, 1.8f), LeafA);
		AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 610), FRotator::ZeroRotator, FVector(1.2f, 1.2f, 1.0f), BlossomGold);
	}
}

void ABuildingActor::BuildConstructionScaffold()
{
	ClearVisualParts();
	const FLinearColor Timber(0.62f, 0.45f, 0.27f);
	const FLinearColor Crate(0.76f, 0.58f, 0.36f);

	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 6), FRotator::ZeroRotator,
		FVector(3.4f, 3.4f, 0.12f), FLinearColor(0.50f, 0.42f, 0.31f), true);

	const float P = 140.0f;
	for (float X : { -P, P })
	{
		for (float Y : { -P, P })
		{
			AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(X, Y, 65), FRotator::ZeroRotator,
				FVector(0.18f, 0.18f, 1.3f), Timber);
		}
	}
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(-60, 40, 38), FRotator::ZeroRotator, FVector(0.7f, 0.7f, 0.65f), Crate);
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(50, -30, 30), FRotator(0, 22, 0), FVector(0.9f, 0.5f, 0.5f), Crate);
}

void ABuildingActor::BuildBurrowMesh()
{
	ClearVisualParts();
	// Cozy domed turf cottage + round timber door
	AddShapePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0, 0, 30), FRotator::ZeroRotator,
		FVector(3.2f, 3.2f, 2.2f), FLinearColor(0.45f, 0.62f, 0.36f), true);
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(135, 0, 58), FRotator(90, 0, 0),
		FVector(1.05f, 1.05f, 0.32f), FLinearColor(0.48f, 0.31f, 0.18f));
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(150, 0, 58), FRotator(90, 0, 0),
		FVector(0.80f, 0.80f, 0.12f), FLinearColor(0.92f, 0.76f, 0.42f));
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-40, 60, 155), FRotator::ZeroRotator,
		FVector(0.45f, 0.45f, 0.75f), FLinearColor(0.55f, 0.49f, 0.44f));
}

void ABuildingActor::BuildCropPlotMesh(ESeason CurrentSeason)
{
	ClearVisualParts();
	const FLinearColor Soil(0.35f, 0.24f, 0.15f);
	const FLinearColor Fence(0.60f, 0.44f, 0.26f);

	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 15), FRotator::ZeroRotator,
		FVector(3.4f, 3.4f, 0.30f), Soil, true);

	const float F = 165.0f;
	for (float X : { -F, F })
	{
		for (float Y : { -F, F })
		{
			AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(X, Y, 42), FRotator::ZeroRotator,
				FVector(0.18f, 0.18f, 0.65f), Fence);
		}
	}

	// Seasonal crop clusters
	FLinearColor CropColor(0.78f, 0.24f, 0.42f); // Spring Berries
	const TCHAR* CropShape = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	FVector CropScale(0.52f, 0.52f, 0.42f);
	if (CurrentSeason == ESeason::Summer)
	{
		CropColor = FLinearColor(0.35f, 0.66f, 0.42f); // Melons
		CropScale = FVector(0.62f, 0.62f, 0.50f);
	}
	else if (CurrentSeason == ESeason::Autumn)
	{
		CropColor = FLinearColor(0.85f, 0.48f, 0.16f); // Pumpkins
		CropScale = FVector(0.64f, 0.64f, 0.48f);
	}
	else if (CurrentSeason == ESeason::Winter)
	{
		CropColor = FLinearColor(0.65f, 0.43f, 0.31f); // RootVeg
		CropShape = TEXT("/Engine/BasicShapes/Cone.Cone");
		CropScale = FVector(0.45f, 0.45f, 0.60f);
	}

	for (int32 r = -1; r <= 1; ++r)
	{
		for (int32 c = -1; c <= 1; ++c)
		{
			AddShapePart(CropShape, FVector(r * 92.0f, c * 92.0f, 44.0f), FRotator::ZeroRotator, CropScale, CropColor);
		}
	}
}

void ABuildingActor::BuildLumberYardMesh()
{
	ClearVisualParts();
	const FLinearColor Log(0.49f, 0.32f, 0.18f);
	const FLinearColor Roof(0.66f, 0.38f, 0.23f);

	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 8), FRotator::ZeroRotator,
		FVector(3.4f, 3.4f, 0.16f), FLinearColor(0.54f, 0.47f, 0.36f), true);

	// 4 posts + slanted awning
	for (float X : { -120.0f, 120.0f })
	{
		for (float Y : { -120.0f, 120.0f })
		{
			AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(X, Y, 90), FRotator::ZeroRotator,
				FVector(0.20f, 0.20f, 1.65f), Log);
		}
	}
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 178), FRotator(0, 0, 10),
		FVector(3.0f, 3.0f, 0.16f), Roof);

	// Stacked logs
	for (int32 i = 0; i < 3; ++i)
	{
		AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-40, -55 + i * 52.0f, 38), FRotator(90, 0, 0),
			FVector(0.46f, 0.46f, 1.8f), Log);
	}
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-40, -28, 76), FRotator(90, 0, 0),
		FVector(0.44f, 0.44f, 1.8f), FLinearColor(0.58f, 0.40f, 0.24f));
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-40, 26, 76), FRotator(90, 0, 0),
		FVector(0.44f, 0.44f, 1.8f), FLinearColor(0.58f, 0.40f, 0.24f));
}

void ABuildingActor::BuildKitchenMesh()
{
	ClearVisualParts();
	// Cream plaster cottage + terracotta cone roof + stone chimney
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 88), FRotator::ZeroRotator,
		FVector(2.5f, 2.5f, 1.65f), FLinearColor(0.91f, 0.84f, 0.72f), true);
	AddShapePart(TEXT("/Engine/BasicShapes/Cone.Cone"), FVector(0, 0, 222), FRotator::ZeroRotator,
		FVector(3.2f, 3.2f, 1.45f), FLinearColor(0.76f, 0.34f, 0.22f));
	AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(-85, 85, 220), FRotator::ZeroRotator,
		FVector(0.48f, 0.48f, 1.35f), FLinearColor(0.54f, 0.52f, 0.50f));
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(128, 0, 52), FRotator::ZeroRotator,
		FVector(0.18f, 0.72f, 0.96f), FLinearColor(0.45f, 0.29f, 0.17f));
}

void ABuildingActor::BuildWorkshopMesh()
{
	ClearVisualParts();
	// Timber hall + slate blue gabled roof + workbench
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 92), FRotator::ZeroRotator,
		FVector(3.0f, 2.3f, 1.75f), FLinearColor(0.60f, 0.44f, 0.29f), true);
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, 200), FRotator(0, 0, 0),
		FVector(3.25f, 2.55f, 0.55f), FLinearColor(0.32f, 0.44f, 0.58f));
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(165, 0, 42), FRotator::ZeroRotator,
		FVector(0.75f, 1.4f, 0.75f), FLinearColor(0.38f, 0.39f, 0.43f));
}

void ABuildingActor::BuildFestivalStallMesh()
{
	ClearVisualParts();
	const FLinearColor PostColor(0.56f, 0.39f, 0.22f);
	// Counter
	AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(45, 0, 48), FRotator::ZeroRotator,
		FVector(1.0f, 2.6f, 0.90f), FLinearColor(0.72f, 0.54f, 0.34f), true);
	// 4 posts
	for (float X : { -95.0f, 95.0f })
	{
		for (float Y : { -125.0f, 125.0f })
		{
			AddShapePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(X, Y, 108), FRotator::ZeroRotator,
				FVector(0.16f, 0.16f, 2.1f), PostColor);
		}
	}
	// Striped awning (alternating crimson/cream boxes)
	for (int32 i = 0; i < 5; ++i)
	{
		const FLinearColor Stripe = (i % 2 == 0)
			? FLinearColor(0.78f, 0.25f, 0.28f)
			: FLinearColor(0.96f, 0.92f, 0.84f);
		AddShapePart(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, -108.0f + i * 54.0f, 212), FRotator(14, 0, 0),
			FVector(2.55f, 0.54f, 0.18f), Stripe);
	}
}
