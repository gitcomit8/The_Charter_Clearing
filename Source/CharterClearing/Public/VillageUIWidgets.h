#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CharterTypes.h"
#include "VillageUIWidgets.generated.h"

class UCanvasPanel;
class UBorder;
class UVerticalBox;
class UHorizontalBox;
class UTextBlock;
class UButton;
class USlider;
class UVillageSubsystem;
class UVillageAudioSubsystem;
class AOrbitCameraPawn;

// Lightweight lambda bridge for dynamic UButton / USlider delegates
UCLASS()
class CHARTERCLEARING_API UCharterUIAction : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClick;
	TFunction<void(float)> OnFloatChanged;

	UFUNCTION()
	void HandleClick()
	{
		if (OnClick) OnClick();
	}

	UFUNCTION()
	void HandleFloat(float Value)
	{
		if (OnFloatChanged) OnFloatChanged(Value);
	}
};

enum class ECharterOverlay : uint8
{
	None = 0,
	Tutorial = 1,
	Market = 2,
	Festival = 3,
	Policy = 4,
	SeasonCard = 5,
	Victory = 6,
	PauseMenu = 7,
	Settings = 8,
	Credits = 9,
	ConfirmDemolish = 10,
	ConfirmSaveOverwrite = 11
};

UCLASS()
class CHARTERCLEARING_API UCharterRootHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void OpenMainMenuMode(bool bOpen);

protected:
	UVillageSubsystem* GetSim() const;
	UVillageAudioSubsystem* GetAudio() const;
	AOrbitCameraPawn* GetCameraPawn() const;

	// Widget builders
	UButton* MakeStyledButton(const FString& Label, const FLinearColor& BgColor, const FLinearColor& TextColor,
		TFunction<void()> Callback, int32 FontSize = 13, bool bEnabled = true, const FString& Tooltip = TEXT(""));
	UTextBlock* MakeText(const FString& Text, int32 FontSize = 13, const FLinearColor& Color = FLinearColor::Black, bool bBold = false);
	UBorder* MakeCard(const FLinearColor& BgColor, float PadH = 14.0f, float PadV = 10.0f);

	void RebuildRootLayout();
	void RefreshHUDTexts();
	void RefreshBottomBuildBar();
	void RefreshInspector();
	void RefreshOverlay();
	void SetOverlay(ECharterOverlay NewOverlay);
	void CloseOverlay();
	void TryDrainModalQueue();

	void BuildMainMenuOverlay(UCanvasPanel* Root);
	void BuildGameplayBars(UCanvasPanel* Root);
	void BuildInspectorPanel(UCanvasPanel* Root);
	void BuildActiveOverlay(UCanvasPanel* Root);

	// Delegate handlers
	UFUNCTION() void HandleClockUpdated(int32 Year, ESeason Season, int32 SeasonDay, int32 DayTimeMs);
	UFUNCTION() void HandleEconomyUpdated(const FHUDStateSnapshot& Snapshot);
	UFUNCTION() void HandleSimSpeedChanged(int32 NewSpeed);
	UFUNCTION() void HandleBuildingSelected(int32 BuildingInstanceID);
	UFUNCTION() void HandlePauseMenuRequested();
	UFUNCTION() void HandleModalQueued(EModalEvent Event);
	UFUNCTION() void HandleToastMessage(const FText& Message, bool bIsError);
	UFUNCTION() void HandleSeasonChanged(ESeason NewSeason);
	UFUNCTION() void HandleFullStateRestored();

	UPROPERTY() UCanvasPanel* RootCanvas = nullptr;
	UPROPERTY() UHorizontalBox* TopBarBox = nullptr;
	UPROPERTY() UHorizontalBox* BottomBarBox = nullptr;
	UPROPERTY() UBorder* InspectorBorder = nullptr;
	UPROPERTY() UVerticalBox* InspectorBox = nullptr;
	UPROPERTY() UBorder* OverlayBackdrop = nullptr;
	UPROPERTY() UVerticalBox* OverlayCardBox = nullptr;
	UPROPERTY() UBorder* ToastBorder = nullptr;
	UPROPERTY() UTextBlock* ToastText = nullptr;

	// Live HUD text pointers
	UPROPERTY() UTextBlock* ResourcesText = nullptr;
	UPROPERTY() UTextBlock* PopMoodText = nullptr;
	UPROPERTY() UTextBlock* ClockText = nullptr;
	UPROPERTY() UTextBlock* SpeedText = nullptr;

	// Action proxies kept alive for GC safety
	UPROPERTY() TArray<UCharterUIAction*> ActionProxies;

	bool bMainMenuActive = false;
	bool bShowAssignList = false;
	int32 SelectedBuildingID = -1;
	int32 PendingDemolishID = -1;
	int32 ActivePolicyTier = 1;
	ECharterOverlay ActiveOverlay = ECharterOverlay::None;
	EModalEvent ActiveTutorialEvent = EModalEvent::None;
	float ToastTimer = 0.0f;
	bool bBoundDelegates = false;
};
