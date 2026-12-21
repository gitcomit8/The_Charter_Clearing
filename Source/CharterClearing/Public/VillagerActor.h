#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CharterTypes.h"
#include "VillagerActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class CHARTERCLEARING_API AVillagerActor : public ACharacter
{
	GENERATED_BODY()

public:
	AVillagerActor();

	void ConfigureSpecies(int32 InVillagerID, ESpecies InSpecies);
	void SetMoveTarget(const FVector& WorldTarget, bool bWorking);
	void SetHungryIndicator(bool bHungry);
	int32 GetVillagerID() const { return VillagerID; }
	ESpecies GetSpecies() const { return Species; }

	virtual void Tick(float DeltaTime) override;

protected:
	UStaticMeshComponent* AddBodyPart(const TCHAR* ShapePath, const FVector& RelLoc, const FRotator& RelRot,
		const FVector& RelScale, const FLinearColor& Color);
	UMaterialInstanceDynamic* MakeColorMat(const FLinearColor& Color);

	UPROPERTY() TArray<UStaticMeshComponent*> BodyParts;
	UPROPERTY() UStaticMeshComponent* HungryDot;

	int32 VillagerID = -1;
	ESpecies Species = ESpecies::Bear;
	FVector CurrentTarget = FVector::ZeroVector;
	bool bHasTarget = false;
	bool bIsWorking = false;
	float BaseMoveSpeed = 240.0f;
	float BobTimer = 0.0f;
};
