#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CharterTypes.h"
#include "OrbitCameraPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;
class AVillagePresentationManager;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBuildingSelected, int32, BuildingInstanceID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPauseMenuRequested);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBuildModeChanged, FName, BuildingID);

UCLASS()
class CHARTERCLEARING_API AOrbitCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AOrbitCameraPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintCallable, Category = "Charter|Camera")
	void EnterBuildMode(FName BuildingID);

	UFUNCTION(BlueprintCallable, Category = "Charter|Camera")
	void ExitBuildMode();

	UFUNCTION(BlueprintPure, Category = "Charter|Camera")
	FName GetActiveBuildModeID() const { return ActiveBuildID; }

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnBuildingSelected OnBuildingSelected;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnPauseMenuRequested OnPauseMenuRequested;

	UPROPERTY(BlueprintAssignable, Category = "Charter|Events")
	FOnBuildModeChanged OnBuildModeChanged;

protected:
	void HandleZoomUp();
	void HandleZoomDown();
	void HandleZoom(float AxisValue);
	void HandleSelectClick();
	void HandleRightClickPressed();
	void HandleRightClickReleased();
	void HandleEscape();
	void HandlePauseToggle();
	void HandleSpeed1();
	void HandleSpeed2();
	void HandleSpeed4();
	void HandleQuickSave();

	bool RaycastGround(FVector& OutHitPoint, AActor*& OutHitActor) const;
	AVillagePresentationManager* FindPresentationManager();
	void ApplyCameraTransform();

	UPROPERTY() USceneComponent* OrbitPivot;
	UPROPERTY() USpringArmComponent* SpringArm;
	UPROPERTY() UCameraComponent* Camera;

	// Locked spec camera values (REQ-CAM-01)
	static constexpr float FixedPitchDeg = -45.0f;
	static constexpr float MinArmLength = 800.0f;
	static constexpr float MaxArmLength = 2800.0f;
	static constexpr float ZoomStep = 200.0f;
	static constexpr float OrbitSpeedDegPerSec = 60.0f;

	float OrbitYaw = 0.0f;
	float ArmLength = 1600.0f;
	bool bIsDraggingOrbit = false;
	FVector2D LastMousePos = FVector2D::ZeroVector;

	FName ActiveBuildID = NAME_None;
	int32 HoveredRing = -1;
	int32 HoveredSector = -1;
	bool bHoveredValid = false;

	UPROPERTY() AVillagePresentationManager* CachedPresManager = nullptr;
};
