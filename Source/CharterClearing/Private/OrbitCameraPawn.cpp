#include "OrbitCameraPawn.h"
#include "VillagePresentationManager.h"
#include "VillageSubsystem.h"
#include "VillageAudioSubsystem.h"
#include "BuildingActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"

AOrbitCameraPawn::AOrbitCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	OrbitPivot = CreateDefaultSubobject<USceneComponent>(TEXT("OrbitPivot"));
	SetRootComponent(OrbitPivot);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(OrbitPivot);
	SpringArm->TargetArmLength = ArmLength;
	SpringArm->bDoCollisionTest = false;
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritRoll = false;
	SpringArm->bInheritYaw = true;
	SpringArm->SetRelativeRotation(FRotator(FixedPitchDeg, 0.0f, 0.0f));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm);
}

void AOrbitCameraPawn::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(FVector::ZeroVector);
	ApplyCameraTransform();
	FindPresentationManager();
}

void AOrbitCameraPawn::ApplyCameraTransform()
{
	OrbitYaw = FRotator::ClampAxis(OrbitYaw);
	ArmLength = FMath::Clamp(ArmLength, MinArmLength, MaxArmLength);
	SetActorRotation(FRotator(0.0f, OrbitYaw, 0.0f));
	if (SpringArm)
	{
		SpringArm->TargetArmLength = ArmLength;
		SpringArm->SetRelativeRotation(FRotator(FixedPitchDeg, 0.0f, 0.0f));
	}
}

void AOrbitCameraPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!PlayerInputComponent) return;

	// Bind keys directly (works seamlessly while simulation is paused)
	PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AOrbitCameraPawn::HandleSelectClick);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AOrbitCameraPawn::HandleRightClickPressed);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AOrbitCameraPawn::HandleRightClickReleased);
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AOrbitCameraPawn::HandleEscape);
	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AOrbitCameraPawn::HandlePauseToggle);
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AOrbitCameraPawn::HandleSpeed1);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AOrbitCameraPawn::HandleSpeed2);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AOrbitCameraPawn::HandleSpeed4);
	PlayerInputComponent->BindKey(EKeys::F5, IE_Pressed, this, &AOrbitCameraPawn::HandleQuickSave);
	PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AOrbitCameraPawn::HandleZoomUp);
	PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AOrbitCameraPawn::HandleZoomDown);
}

void AOrbitCameraPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;

	// Keyboard orbit (A/D or Left/Right)
	float OrbitDir = 0.0f;
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))  OrbitDir -= 1.0f;
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) OrbitDir += 1.0f;
	if (OrbitDir != 0.0f)
	{
		OrbitYaw += OrbitDir * OrbitSpeedDegPerSec * DeltaTime;
		ApplyCameraTransform();
	}

	// RMB drag orbit
	if (bIsDraggingOrbit)
	{
		FVector2D CurMouse;
		if (PC->GetMousePosition(CurMouse.X, CurMouse.Y))
		{
			const float DeltaX = CurMouse.X - LastMousePos.X;
			LastMousePos = CurMouse;
			OrbitYaw += DeltaX * 0.25f;
			ApplyCameraTransform();
		}
	}

	// Ghost placement preview tracking
	if (AVillagePresentationManager* PM = FindPresentationManager())
	{
		if (!ActiveBuildID.IsNone())
		{
			FVector HitPoint;
			AActor* HitActor = nullptr;
			if (RaycastGround(HitPoint, HitActor) && PM->FindNearestPolarSlot(HitPoint, HoveredRing, HoveredSector))
			{
				UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr;
				FBuildingRow Def;
				bHoveredValid = Sub
					&& Sub->IsRingUnlocked(HoveredRing)
					&& !Sub->IsSlotOccupied(HoveredRing, HoveredSector)
					&& Sub->IsBuildingUnlocked(ActiveBuildID)
					&& Sub->GetBuildingDef(ActiveBuildID, Def)
					&& Sub->GetResource(EResourceType::Wood) >= Def.WoodCost
					&& Sub->GetResource(EResourceType::Coins) >= Def.CoinCost;
				PM->UpdateGhostPreview(ActiveBuildID, HoveredRing, HoveredSector, true, bHoveredValid);
			}
			else
			{
				HoveredRing = -1;
				HoveredSector = -1;
				bHoveredValid = false;
				PM->UpdateGhostPreview(ActiveBuildID, -1, -1, false, false);
			}
		}
		else
		{
			PM->UpdateGhostPreview(NAME_None, -1, -1, false, false);
		}
	}
}

void AOrbitCameraPawn::EnterBuildMode(FName BuildingID)
{
	ActiveBuildID = BuildingID;
	OnBuildModeChanged.Broadcast(ActiveBuildID);
}

void AOrbitCameraPawn::ExitBuildMode()
{
	ActiveBuildID = NAME_None;
	if (AVillagePresentationManager* PM = FindPresentationManager())
	{
		PM->UpdateGhostPreview(NAME_None, -1, -1, false, false);
	}
	OnBuildModeChanged.Broadcast(ActiveBuildID);
}

void AOrbitCameraPawn::HandleZoomUp()
{
	HandleZoom(1.0f);
}

void AOrbitCameraPawn::HandleZoomDown()
{
	HandleZoom(-1.0f);
}

void AOrbitCameraPawn::HandleZoom(float AxisValue)
{
	if (AxisValue > 0.0f)      ArmLength -= ZoomStep;
	else if (AxisValue < 0.0f) ArmLength += ZoomStep;
	ApplyCameraTransform();
}

void AOrbitCameraPawn::HandleSelectClick()
{
	UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr;
	UVillageAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageAudioSubsystem>() : nullptr;
	AVillagePresentationManager* PM = FindPresentationManager();
	if (!Sub) return;

	if (!ActiveBuildID.IsNone())
	{
		if (HoveredRing >= 1 && HoveredSector >= 0)
		{
			int32 NewID = 0;
			const ECommandError Err = Sub->TryPlaceBuilding(ActiveBuildID, HoveredRing, HoveredSector, NewID);
			if (Err == ECommandError::None)
			{
				if (Audio) Audio->PlaySFX(TEXT("SFX_Build_Place"), 0.7f);
				ExitBuildMode();
				if (PM) PM->SetSelectedBuildingID(NewID);
				OnBuildingSelected.Broadcast(NewID);
			}
			else if (Audio)
			{
				Audio->PlaySFX(TEXT("SFX_Error_Buzz"), 0.6f);
			}
		}
		return;
	}

	// Select existing building
	FVector HitPoint;
	AActor* HitActor = nullptr;
	if (RaycastGround(HitPoint, HitActor))
	{
		if (ABuildingActor* BA = Cast<ABuildingActor>(HitActor))
		{
			if (BA->GetInstanceID() > 0)
			{
				if (PM) PM->SetSelectedBuildingID(BA->GetInstanceID());
				if (Audio) Audio->PlaySFX(TEXT("SFX_UI_Click"), 0.5f);
				OnBuildingSelected.Broadcast(BA->GetInstanceID());
				return;
			}
		}
	}
	if (PM) PM->SetSelectedBuildingID(-1);
	OnBuildingSelected.Broadcast(-1);
}

void AOrbitCameraPawn::HandleRightClickPressed()
{
	if (!ActiveBuildID.IsNone())
	{
		ExitBuildMode();
		return;
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		bIsDraggingOrbit = true;
		PC->GetMousePosition(LastMousePos.X, LastMousePos.Y);
	}
}

void AOrbitCameraPawn::HandleRightClickReleased()
{
	bIsDraggingOrbit = false;
}

void AOrbitCameraPawn::HandleEscape()
{
	if (!ActiveBuildID.IsNone())
	{
		ExitBuildMode();
		return;
	}
	OnPauseMenuRequested.Broadcast();
}

void AOrbitCameraPawn::HandlePauseToggle()
{
	if (UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr)
	{
		Sub->TogglePause();
	}
}

void AOrbitCameraPawn::HandleSpeed1()
{
	if (UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr)
	{
		Sub->SetSimSpeed(1);
	}
}

void AOrbitCameraPawn::HandleSpeed2()
{
	if (UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr)
	{
		Sub->SetSimSpeed(2);
	}
}

void AOrbitCameraPawn::HandleSpeed4()
{
	if (UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr)
	{
		Sub->SetSimSpeed(4);
	}
}

void AOrbitCameraPawn::HandleQuickSave()
{
	if (UVillageSubsystem* Sub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr)
	{
		Sub->SaveGameToSlot(UVillageSubsystem::DefaultSaveSlot);
	}
}

bool AOrbitCameraPawn::RaycastGround(FVector& OutHitPoint, AActor*& OutHitActor) const
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return false;
	FHitResult Hit;
	if (PC->GetHitResultUnderCursor(ECC_Visibility, false, Hit))
	{
		OutHitPoint = Hit.Location;
		OutHitActor = Hit.GetActor();
		return true;
	}
	return false;
}

AVillagePresentationManager* AOrbitCameraPawn::FindPresentationManager()
{
	if (CachedPresManager && IsValid(CachedPresManager))
	{
		return CachedPresManager;
	}
	for (TActorIterator<AVillagePresentationManager> It(GetWorld()); It; ++It)
	{
		CachedPresManager = *It;
		return CachedPresManager;
	}
	return nullptr;
}
