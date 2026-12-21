#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CharterTypes.h"
#include "BuildingActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UCapsuleComponent;
class UMaterialInstanceDynamic;

UCLASS()
class CHARTERCLEARING_API ABuildingActor : public AActor
{
	GENERATED_BODY()

public:
	ABuildingActor();

	void ConfigureAsCharterTree(bool bBloomed);
	void ConfigureFromState(const FBuildingState& State, ESeason CurrentSeason);
	void SetCharterBloomed(bool bBloomed);
	void SetHighlight(bool bSelected);
	int32 GetInstanceID() const { return InstanceID; }
	FName GetBuildingID() const { return BuildingID; }
	FVector GetWorkApproachLocation(int32 WorkerSlotIndex) const;

protected:
	void ClearVisualParts();
	UStaticMeshComponent* AddShapePart(const TCHAR* ShapePath, const FVector& RelLoc, const FRotator& RelRot,
		const FVector& RelScale, const FLinearColor& Color, bool bAllowCollision = false);
	UMaterialInstanceDynamic* MakeColorMat(const FLinearColor& Color, float Roughness = 0.72f);

	void BuildCharterTreeMesh(bool bBloomed);
	void BuildConstructionScaffold();
	void BuildBurrowMesh();
	void BuildCropPlotMesh(ESeason CurrentSeason);
	void BuildLumberYardMesh();
	void BuildKitchenMesh();
	void BuildWorkshopMesh();
	void BuildFestivalStallMesh();

	UPROPERTY() USceneComponent* SceneRoot;
	UPROPERTY() UCapsuleComponent* FixedCollision;
	UPROPERTY() USceneComponent* VisualRoot;
	UPROPERTY() TArray<UStaticMeshComponent*> VisualParts;
	UPROPERTY() UStaticMeshComponent* SelectionRing;

	int32 InstanceID = -1;
	FName BuildingID;
	int32 CachedLevel = 1;
	EBuildingState CachedState = EBuildingState::Constructing;
	ESeason CachedSeason = ESeason::Spring;
	bool bIsCharterTree = false;
	bool bCharterBloomed = false;
};
