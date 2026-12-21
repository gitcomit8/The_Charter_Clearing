#include "VillageUIWidgets.h"
#include "CharterTheme.h"
#include "VillageSubsystem.h"
#include "VillageAudioSubsystem.h"
#include "OrbitCameraPawn.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/SizeBox.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/SlateBrush.h"

TSharedRef<SWidget> UCharterRootHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetTree->RootWidget = RootCanvas;
	}
	return Super::RebuildWidget();
}

void UCharterRootHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UVillageSubsystem* Sim = GetSim())
	{
		if (!bBoundDelegates)
		{
			Sim->OnClockUpdated.AddDynamic(this, &UCharterRootHUDWidget::HandleClockUpdated);
			Sim->OnEconomyUpdated.AddDynamic(this, &UCharterRootHUDWidget::HandleEconomyUpdated);
			Sim->OnSimSpeedChanged.AddDynamic(this, &UCharterRootHUDWidget::HandleSimSpeedChanged);
			Sim->OnModalQueued.AddDynamic(this, &UCharterRootHUDWidget::HandleModalQueued);
			Sim->OnToastMessage.AddDynamic(this, &UCharterRootHUDWidget::HandleToastMessage);
			Sim->OnSeasonChanged.AddDynamic(this, &UCharterRootHUDWidget::HandleSeasonChanged);
			Sim->OnFullStateRestored.AddDynamic(this, &UCharterRootHUDWidget::HandleFullStateRestored);
			bBoundDelegates = true;
		}
	}

	if (AOrbitCameraPawn* Cam = GetCameraPawn())
	{
		Cam->OnBuildingSelected.AddUniqueDynamic(this, &UCharterRootHUDWidget::HandleBuildingSelected);
		Cam->OnPauseMenuRequested.AddUniqueDynamic(this, &UCharterRootHUDWidget::HandlePauseMenuRequested);
	}

	const FString MapName = GetWorld() ? GetWorld()->GetMapName() : TEXT("");
	bMainMenuActive = MapName.Contains(TEXT("L_MainMenu"));

	RebuildRootLayout();
	if (!bMainMenuActive)
	{
		TryDrainModalQueue();
	}
}

void UCharterRootHUDWidget::NativeDestruct()
{
	ActionProxies.Empty();
	Super::NativeDestruct();
}

void UCharterRootHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (ToastTimer > 0.0f)
	{
		ToastTimer -= InDeltaTime;
		if (ToastTimer <= 0.0f && ToastBorder)
		{
			ToastBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UCharterRootHUDWidget::OpenMainMenuMode(bool bOpen)
{
	bMainMenuActive = bOpen;
	ActiveOverlay = ECharterOverlay::None;
	RebuildRootLayout();
}

UVillageSubsystem* UCharterRootHUDWidget::GetSim() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageSubsystem>() : nullptr;
}

UVillageAudioSubsystem* UCharterRootHUDWidget::GetAudio() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UVillageAudioSubsystem>() : nullptr;
}

AOrbitCameraPawn* UCharterRootHUDWidget::GetCameraPawn() const
{
	APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<AOrbitCameraPawn>(PC->GetPawn()) : nullptr;
}

UTextBlock* UCharterRootHUDWidget::MakeText(const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold)
{
	UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TB->SetText(FText::FromString(Text));
	TB->SetColorAndOpacity(FSlateColor(Color));
	TB->SetFont(bBold ? CharterTheme::HeaderFont(FontSize) : CharterTheme::BodyFont(FontSize));
	TB->SetAutoWrapText(false);
	return TB;
}

UBorder* UCharterRootHUDWidget::MakeCard(const FLinearColor& BgColor, float PadH, float PadV)
{
	UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush;
	Brush.TintColor = FSlateColor(BgColor);
	B->SetBrush(Brush);
	B->SetBrushColor(BgColor);
	B->SetPadding(FMargin(PadH, PadV));
	return B;
}

UButton* UCharterRootHUDWidget::MakeStyledButton(const FString& Label, const FLinearColor& BgColor, const FLinearColor& TextColor,
	TFunction<void()> Callback, int32 FontSize, bool bEnabled, const FString& Tooltip)
{
	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Btn->SetIsEnabled(bEnabled);

	FButtonStyle Style = Btn->GetStyle();
	auto MakeBrush = [](const FLinearColor& C) -> FSlateBrush
	{
		FSlateBrush Br;
		Br.TintColor = FSlateColor(C);
		return Br;
	};
	Style.SetNormal(MakeBrush(bEnabled ? BgColor : CharterTheme::DisabledGrey));
	Style.SetHovered(MakeBrush(bEnabled ? BgColor * 1.12f : CharterTheme::DisabledGrey));
	Style.SetPressed(MakeBrush(bEnabled ? BgColor * 0.88f : CharterTheme::DisabledGrey));
	Style.SetDisabled(MakeBrush(CharterTheme::DisabledGrey));
	Btn->SetStyle(Style);

	if (!Tooltip.IsEmpty())
	{
		Btn->SetToolTipText(FText::FromString(Tooltip));
	}

	UTextBlock* TB = MakeText(Label, FontSize, bEnabled ? TextColor : CharterTheme::SlateText, true);
	Btn->AddChild(TB);

	UCharterUIAction* Action = NewObject<UCharterUIAction>(this);
	Action->OnClick = [this, Callback]()
	{
		if (UVillageAudioSubsystem* Audio = GetAudio())
		{
			Audio->PlaySFX(TEXT("SFX_UI_Click"), 0.45f);
		}
		if (Callback) Callback();
	};
	ActionProxies.Add(Action);
	Btn->OnClicked.AddDynamic(Action, &UCharterUIAction::HandleClick);
	return Btn;
}

void UCharterRootHUDWidget::RebuildRootLayout()
{
	if (!RootCanvas) return;
	RootCanvas->ClearChildren();
	ActionProxies.Empty();

	TopBarBox = nullptr;
	BottomBarBox = nullptr;
	InspectorBorder = nullptr;
	InspectorBox = nullptr;
	OverlayBackdrop = nullptr;
	OverlayCardBox = nullptr;
	ToastBorder = nullptr;
	ToastText = nullptr;
	ResourcesText = nullptr;
	PopMoodText = nullptr;
	ClockText = nullptr;
	SpeedText = nullptr;

	if (bMainMenuActive)
	{
		BuildMainMenuOverlay(RootCanvas);
		if (ActiveOverlay == ECharterOverlay::Settings || ActiveOverlay == ECharterOverlay::Credits)
		{
			BuildActiveOverlay(RootCanvas);
		}
		return;
	}

	BuildGameplayBars(RootCanvas);
	BuildInspectorPanel(RootCanvas);

	// Toast notification banner (centered above bottom bar)
	ToastBorder = MakeCard(CharterTheme::SlateText, 18.0f, 8.0f);
	ToastText = MakeText(TEXT(""), 14, CharterTheme::WhiteText, true);
	ToastBorder->SetContent(ToastText);
	ToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ToastSlot = RootCanvas->AddChildToCanvas(ToastBorder))
	{
		ToastSlot->SetAnchors(FAnchors(0.5f, 1.0f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		ToastSlot->SetPosition(FVector2D(0.0f, -76.0f));
		ToastSlot->SetAutoSize(true);
	}

	RefreshHUDTexts();
	RefreshBottomBuildBar();
	RefreshInspector();

	if (ActiveOverlay != ECharterOverlay::None)
	{
		BuildActiveOverlay(RootCanvas);
	}
}

void UCharterRootHUDWidget::BuildMainMenuOverlay(UCanvasPanel* Root)
{
	UBorder* FullBg = MakeCard(FLinearColor(0.14f, 0.24f, 0.18f, 0.96f), 0.0f, 0.0f);
	if (UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(FullBg))
	{
		BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BgSlot->SetOffsets(FMargin(0));
	}

	UBorder* Card = MakeCard(CharterTheme::ParchmentBg, 40.0f, 34.0f);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Card->SetContent(Box);

	Box->AddChildToVerticalBox(MakeText(TEXT("THE CHARTER CLEARING"), 28, CharterTheme::SlateText, true))->SetPadding(FMargin(0, 0, 0, 6));
	Box->AddChildToVerticalBox(MakeText(TEXT("Cozy Woodland Village Simulator  |  v2.0 MVP"), 13, CharterTheme::BorderBrown, false))->SetPadding(FMargin(0, 0, 0, 22));

	auto AddMenuBtn = [this, Box](const FString& Label, const FLinearColor& Color, TFunction<void()> Fn, bool bEnabled = true)
	{
		UButton* B = MakeStyledButton(Label, Color, CharterTheme::WhiteText, MoveTemp(Fn), 16, bEnabled);
		Box->AddChildToVerticalBox(B)->SetPadding(FMargin(0, 5));
	};

	AddMenuBtn(TEXT("New Game"), CharterTheme::ForestAccent, [this]()
	{
		if (UVillageSubsystem* Sim = GetSim()) Sim->StartNewGame();
		bMainMenuActive = false;
		if (APlayerController* PC = GetOwningPlayer())
		{
			PC->ClientTravel(TEXT("/Game/Maps/L_Village"), ETravelType::TRAVEL_Absolute);
		}
		else
		{
			RebuildRootLayout();
		}
	});

	const bool bHasSave = GetSim() && GetSim()->DoesSaveExist(UVillageSubsystem::DefaultSaveSlot);
	AddMenuBtn(TEXT("Continue"), CharterTheme::BorderBrown, [this]()
	{
		if (UVillageSubsystem* Sim = GetSim()) Sim->LoadGameFromSlot(UVillageSubsystem::DefaultSaveSlot);
		bMainMenuActive = false;
		RebuildRootLayout();
	}, bHasSave);

	AddMenuBtn(TEXT("Settings"), CharterTheme::SlateText, [this]() { SetOverlay(ECharterOverlay::Settings); });
	AddMenuBtn(TEXT("Credits"), CharterTheme::SlateText, [this]() { SetOverlay(ECharterOverlay::Credits); });
	AddMenuBtn(TEXT("Quit"), CharterTheme::CrimsonError, [this]()
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	});

	if (UCanvasPanelSlot* CardSlot = Root->AddChildToCanvas(Card))
	{
		CardSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CardSlot->SetAutoSize(true);
	}
}

void UCharterRootHUDWidget::BuildGameplayBars(UCanvasPanel* Root)
{
	// Top Resource / Clock / Speed Bar
	UBorder* TopBorder = MakeCard(CharterTheme::ParchmentBg, 14.0f, 8.0f);
	TopBarBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TopBorder->SetContent(TopBarBox);

	ResourcesText = MakeText(TEXT(""), 14, CharterTheme::SlateText, true);
	PopMoodText   = MakeText(TEXT(""), 14, CharterTheme::SlateText, true);
	ClockText     = MakeText(TEXT(""), 14, CharterTheme::SlateText, true);
	SpeedText     = MakeText(TEXT(""), 13, CharterTheme::ForestAccent, true);

	TopBarBox->AddChildToHorizontalBox(ResourcesText)->SetPadding(FMargin(0, 0, 18, 0));
	TopBarBox->AddChildToHorizontalBox(PopMoodText)->SetPadding(FMargin(0, 0, 18, 0));
	TopBarBox->AddChildToHorizontalBox(ClockText)->SetPadding(FMargin(0, 0, 10, 0));
	TopBarBox->AddChildToHorizontalBox(SpeedText)->SetPadding(FMargin(0, 0, 10, 0));

	auto AddSpeedBtn = [this](const FString& Label, int32 Spd)
	{
		UButton* Btn = MakeStyledButton(Label, CharterTheme::ForestAccent, CharterTheme::WhiteText, [this, Spd]()
		{
			if (UVillageSubsystem* Sim = GetSim()) Sim->SetSimSpeed(Spd);
		}, 12);
		TopBarBox->AddChildToHorizontalBox(Btn)->SetPadding(FMargin(2, 0));
	};
	AddSpeedBtn(TEXT("||"), 0);
	AddSpeedBtn(TEXT("1x"), 1);
	AddSpeedBtn(TEXT("2x"), 2);
	AddSpeedBtn(TEXT("4x"), 4);

	UButton* MenuBtn = MakeStyledButton(TEXT("Menu"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]()
	{
		SetOverlay(ECharterOverlay::PauseMenu);
	}, 12);
	TopBarBox->AddChildToHorizontalBox(MenuBtn)->SetPadding(FMargin(10, 0, 0, 0));

	if (UCanvasPanelSlot* TopSlot = Root->AddChildToCanvas(TopBorder))
	{
		TopSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 0.0f));
		TopSlot->SetOffsets(FMargin(10, 8, 10, 52));
		TopSlot->SetAutoSize(true);
	}

	// Bottom Build & Panels Bar
	UBorder* BottomBorder = MakeCard(CharterTheme::ParchmentBg, 14.0f, 8.0f);
	BottomBarBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	BottomBorder->SetContent(BottomBarBox);

	if (UCanvasPanelSlot* BotSlot = Root->AddChildToCanvas(BottomBorder))
	{
		BotSlot->SetAnchors(FAnchors(0.5f, 1.0f));
		BotSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		BotSlot->SetPosition(FVector2D(0.0f, -10.0f));
		BotSlot->SetAutoSize(true);
	}
}

void UCharterRootHUDWidget::BuildInspectorPanel(UCanvasPanel* Root)
{
	InspectorBorder = MakeCard(CharterTheme::ParchmentBg, 14.0f, 12.0f);
	InspectorBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	InspectorBorder->SetContent(InspectorBox);
	InspectorBorder->SetVisibility(ESlateVisibility::Collapsed);

	if (UCanvasPanelSlot* InspSlot = Root->AddChildToCanvas(InspectorBorder))
	{
		InspSlot->SetAnchors(FAnchors(1.0f, 0.5f));
		InspSlot->SetAlignment(FVector2D(1.0f, 0.5f));
		InspSlot->SetPosition(FVector2D(-12.0f, 0.0f));
		InspSlot->SetAutoSize(true);
	}
}

void UCharterRootHUDWidget::RefreshHUDTexts()
{
	UVillageSubsystem* Sim = GetSim();
	if (!Sim || !ResourcesText) return;

	ResourcesText->SetText(FText::FromString(FString::Printf(
		TEXT("W:%d   B:%d  M:%d  P:%d  R:%d   Food:%d   Cr:%d   Coins:%d   Pr:%d"),
		Sim->GetResource(EResourceType::Wood),
		Sim->GetResource(EResourceType::Berries),
		Sim->GetResource(EResourceType::Melons),
		Sim->GetResource(EResourceType::Pumpkins),
		Sim->GetResource(EResourceType::RootVeg),
		Sim->GetResource(EResourceType::Food),
		Sim->GetResource(EResourceType::Crafts),
		Sim->GetResource(EResourceType::Coins),
		Sim->GetResource(EResourceType::Prestige))));

	const bool bOverCap = Sim->GetPopulation() > Sim->GetPopCap();
	PopMoodText->SetColorAndOpacity(FSlateColor(bOverCap ? CharterTheme::AmberWarning : CharterTheme::SlateText));
	PopMoodText->SetText(FText::FromString(FString::Printf(TEXT("Pop %d/%d   Mood %d%%   Tier %d"),
		Sim->GetPopulation(), Sim->GetPopCap(), Sim->GetMood(), Sim->GetUnlockedTier())));

	ClockText->SetText(FText::FromString(FString::Printf(TEXT("Y%d %s D%d (%02ds)"),
		Sim->GetYear(), *UVillageSubsystem::GetSeasonDisplayName(Sim->GetSeason()), Sim->GetSeasonDay(), Sim->GetDayTimeMs() / 1000)));

	SpeedText->SetText(FText::FromString(Sim->GetSimSpeed() == 0 ? TEXT("[PAUSED]") : FString::Printf(TEXT("[%dx]"), Sim->GetSimSpeed())));
}

void UCharterRootHUDWidget::RefreshBottomBuildBar()
{
	UVillageSubsystem* Sim = GetSim();
	if (!Sim || !BottomBarBox) return;
	BottomBarBox->ClearChildren();

	BottomBarBox->AddChildToHorizontalBox(MakeText(TEXT("BUILD:"), 13, CharterTheme::BorderBrown, true))->SetPadding(FMargin(0, 4, 8, 0));

	static const FName AllBuildings[] = {
		TEXT("Burrow"), TEXT("CropPlot"), TEXT("LumberYard"),
		TEXT("Kitchen"), TEXT("Workshop"), TEXT("FestivalStall")
	};

	for (const FName& BID : AllBuildings)
	{
		FBuildingRow Def;
		if (!Sim->GetBuildingDef(BID, Def)) continue;
		const bool bUnlocked = Sim->IsBuildingUnlocked(BID);
		const FString Label = bUnlocked
			? FString::Printf(TEXT("%s (%dW%s)"), *Def.DisplayName.ToString(), Def.WoodCost,
				Def.CoinCost > 0 ? *FString::Printf(TEXT(" %dC"), Def.CoinCost) : TEXT(""))
			: FString::Printf(TEXT("%s*"), *Def.DisplayName.ToString());
		const FString Tip = bUnlocked
			? FString::Printf(TEXT("Click to place %s"), *Def.DisplayName.ToString())
			: FString::Printf(TEXT("Unlocks at Tier %d"), Def.UnlockTier);

		UButton* Btn = MakeStyledButton(Label, CharterTheme::ForestAccent, CharterTheme::WhiteText, [this, BID]()
		{
			if (AOrbitCameraPawn* Cam = GetCameraPawn())
			{
				Cam->EnterBuildMode(BID);
				HandleToastMessage(FText::FromString(FString::Printf(TEXT("Click an unlocked ring slot to place %s (RMB/Esc cancels)"), *BID.ToString())), false);
			}
		}, 12, bUnlocked, Tip);
		BottomBarBox->AddChildToHorizontalBox(Btn)->SetPadding(FMargin(3, 0));
	}

	BottomBarBox->AddChildToHorizontalBox(MakeText(TEXT(" | "), 13, CharterTheme::BorderBrown, true))->SetPadding(FMargin(6, 4, 6, 0));

	BottomBarBox->AddChildToHorizontalBox(MakeStyledButton(TEXT("Market"), CharterTheme::BorderBrown, CharterTheme::WhiteText, [this]()
	{
		SetOverlay(ECharterOverlay::Market);
	}, 12))->SetPadding(FMargin(3, 0));

	BottomBarBox->AddChildToHorizontalBox(MakeStyledButton(TEXT("Policy"), CharterTheme::BorderBrown, CharterTheme::WhiteText, [this]()
	{
		UVillageSubsystem* S = GetSim();
		if (S && !(S->HasPolicy(TEXT("NightMarket")) || S->HasPolicy(TEXT("EarlyRest")))) ActivePolicyTier = 1;
		else if (S && !(S->HasPolicy(TEXT("ApprenticeShifts")) || S->HasPolicy(TEXT("MasterGuild")))) ActivePolicyTier = 2;
		else ActivePolicyTier = 3;
		SetOverlay(ECharterOverlay::Policy);
	}, 12))->SetPadding(FMargin(3, 0));

	BottomBarBox->AddChildToHorizontalBox(MakeStyledButton(TEXT("Festival"), CharterTheme::AmberWarning, CharterTheme::SlateText, [this]()
	{
		SetOverlay(ECharterOverlay::Festival);
	}, 12))->SetPadding(FMargin(3, 0));
}

void UCharterRootHUDWidget::RefreshInspector()
{
	UVillageSubsystem* Sim = GetSim();
	if (!Sim || !InspectorBorder || !InspectorBox) return;
	InspectorBox->ClearChildren();

	FBuildingState B;
	if (SelectedBuildingID <= 0 || !Sim->GetBuildingByID(SelectedBuildingID, B))
	{
		InspectorBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FBuildingRow Def;
	Sim->GetBuildingDef(B.BuildingID, Def);
	InspectorBorder->SetVisibility(ESlateVisibility::Visible);

	InspectorBox->AddChildToVerticalBox(MakeText(
		FString::Printf(TEXT("%s  (Lv%d)"), *Def.DisplayName.ToString(), B.Level), 16, CharterTheme::SlateText, true))->SetPadding(FMargin(0, 0, 0, 4));

	const FString StateStr = (B.State == EBuildingState::Constructing) ? FString::Printf(TEXT("Building: %d%%"), (B.ProgressMs * 100) / FMath::Max(1, Def.BuildDurationMs))
		: (B.State == EBuildingState::Upgrading ? FString::Printf(TEXT("Upgrading: %d%%"), (B.ProgressMs * 100) / FMath::Max(1, Def.UpgradeDurationMs)) : TEXT("Active"));
	InspectorBox->AddChildToVerticalBox(MakeText(StateStr, 12, CharterTheme::BorderBrown, false))->SetPadding(FMargin(0, 0, 0, 6));

	if (B.StatusBadge == EBuildingBadge::WaitingForInput)
	{
		InspectorBox->AddChildToVerticalBox(MakeText(TEXT("! Waiting for inputs"), 12, CharterTheme::AmberWarning, true))->SetPadding(FMargin(0, 0, 0, 4));
	}
	else if (B.StatusBadge == EBuildingBadge::StorageFull)
	{
		InspectorBox->AddChildToVerticalBox(MakeText(TEXT("! Output storage full"), 12, CharterTheme::CrimsonError, true))->SetPadding(FMargin(0, 0, 0, 4));
	}

	if (B.State == EBuildingState::Constructing)
	{
		InspectorBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Cancel Build (100% Refund)"), CharterTheme::CrimsonError, CharterTheme::WhiteText, [this]()
		{
			if (UVillageSubsystem* S = GetSim()) S->TryCancelConstruction(SelectedBuildingID);
			SelectedBuildingID = -1;
			RefreshInspector();
		}, 12))->SetPadding(FMargin(0, 6, 0, 0));
		return;
	}

	// Production controls
	const int32 MaxSlots = Sim->GetEffectiveMaxSlots(B);
	if (MaxSlots > 0)
	{
		// Shift toggle
		UHorizontalBox* ShiftRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ShiftRow->AddChildToHorizontalBox(MakeText(TEXT("Shift: "), 12, CharterTheme::SlateText, true))->SetPadding(FMargin(0, 4, 4, 0));
		const bool bIsCrunch = (B.ShiftState == EShiftState::Crunch);
		ShiftRow->AddChildToHorizontalBox(MakeStyledButton(TEXT("Normal"), !bIsCrunch ? CharterTheme::ForestAccent : CharterTheme::ParchmentDark,
			!bIsCrunch ? CharterTheme::WhiteText : CharterTheme::SlateText, [this]()
			{
				if (UVillageSubsystem* S = GetSim()) S->TrySetShift(SelectedBuildingID, EShiftState::Normal);
				RefreshInspector();
			}, 11))->SetPadding(FMargin(2, 0));
		ShiftRow->AddChildToHorizontalBox(MakeStyledButton(TEXT("Crunch (+50%)"), bIsCrunch ? CharterTheme::AmberWarning : CharterTheme::ParchmentDark,
			CharterTheme::SlateText, [this]()
			{
				if (UVillageSubsystem* S = GetSim()) S->TrySetShift(SelectedBuildingID, EShiftState::Crunch);
				RefreshInspector();
			}, 11, Sim->GetMood() >= 20, TEXT("-3 Mood/day per Crunch building; disabled below 20% Mood")))->SetPadding(FMargin(2, 0));
		InspectorBox->AddChildToVerticalBox(ShiftRow)->SetPadding(FMargin(0, 4));

		// Recipe mode toggle for FestivalStall
		if (B.BuildingID == TEXT("FestivalStall"))
		{
			UHorizontalBox* RecRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			RecRow->AddChildToHorizontalBox(MakeStyledButton(TEXT("Auto"), B.RecipeMode == ERecipeMode::Auto ? CharterTheme::ForestAccent : CharterTheme::ParchmentDark,
				CharterTheme::WhiteText, [this]() { if (auto* S = GetSim()) S->TrySetRecipeMode(SelectedBuildingID, ERecipeMode::Auto); RefreshInspector(); }, 11))->SetPadding(FMargin(2, 0));
			RecRow->AddChildToHorizontalBox(MakeStyledButton(TEXT("Crops"), B.RecipeMode == ERecipeMode::SellCrops ? CharterTheme::ForestAccent : CharterTheme::ParchmentDark,
				CharterTheme::WhiteText, [this]() { if (auto* S = GetSim()) S->TrySetRecipeMode(SelectedBuildingID, ERecipeMode::SellCrops); RefreshInspector(); }, 11))->SetPadding(FMargin(2, 0));
			RecRow->AddChildToHorizontalBox(MakeStyledButton(TEXT("Crafts"), B.RecipeMode == ERecipeMode::SellCrafts ? CharterTheme::ForestAccent : CharterTheme::ParchmentDark,
				CharterTheme::WhiteText, [this]() { if (auto* S = GetSim()) S->TrySetRecipeMode(SelectedBuildingID, ERecipeMode::SellCrafts); RefreshInspector(); }, 11))->SetPadding(FMargin(2, 0));
			InspectorBox->AddChildToVerticalBox(RecRow)->SetPadding(FMargin(0, 4));
		}

		InspectorBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Workers (%d/%d):"), B.AssignedVillagerIDs.Num(), MaxSlots),
			13, CharterTheme::SlateText, true))->SetPadding(FMargin(0, 6, 0, 2));

		for (int32 VID : B.AssignedVillagerIDs)
		{
			FVillagerState V;
			if (!Sim->GetVillagerByID(VID, V)) continue;
			UHorizontalBox* WRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			WRow->AddChildToHorizontalBox(MakeText(FString::Printf(TEXT("%s #%d"), *UVillageSubsystem::GetSpeciesDisplayName(V.Species), VID),
				12, CharterTheme::SlateText))->SetPadding(FMargin(0, 3, 8, 0));
			WRow->AddChildToHorizontalBox(MakeStyledButton(TEXT("-"), CharterTheme::CrimsonError, CharterTheme::WhiteText, [this, VID]()
			{
				if (UVillageSubsystem* S = GetSim()) S->TryUnassignWorker(VID);
				RefreshInspector();
			}, 11));
			InspectorBox->AddChildToVerticalBox(WRow)->SetPadding(FMargin(0, 2));
		}

		if (B.AssignedVillagerIDs.Num() < MaxSlots)
		{
			InspectorBox->AddChildToVerticalBox(MakeStyledButton(bShowAssignList ? TEXT("Hide Villagers") : TEXT("+ Assign Worker"),
				CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]()
				{
					bShowAssignList = !bShowAssignList;
					RefreshInspector();
				}, 12))->SetPadding(FMargin(0, 4));

			if (bShowAssignList)
			{
				for (const FVillagerState& V : Sim->GetVillagers())
				{
					if (V.AssignedBuildingID == SelectedBuildingID) continue;
					const FString Tag = (V.AssignedBuildingID == -1) ? TEXT("Idle") : FString::Printf(TEXT("B#%d"), V.AssignedBuildingID);
					const int32 VID = V.VillagerID;
					InspectorBox->AddChildToVerticalBox(MakeStyledButton(
						FString::Printf(TEXT("Assign %s #%d (%s)"), *UVillageSubsystem::GetSpeciesDisplayName(V.Species), VID, *Tag),
						CharterTheme::BorderBrown, CharterTheme::WhiteText, [this, VID]()
						{
							if (UVillageSubsystem* S = GetSim()) S->TryAssignWorker(SelectedBuildingID, VID);
							bShowAssignList = false;
							RefreshInspector();
						}, 11))->SetPadding(FMargin(0, 1));
				}
			}
		}
	}

	// Upgrade & Demolish
	if (B.Level == 1 && B.State == EBuildingState::Active)
	{
		int32 UpW = 0, UpC = 0;
		Sim->GetUpgradeCosts(B.InstanceID, UpW, UpC);
		InspectorBox->AddChildToVerticalBox(MakeStyledButton(
			FString::Printf(TEXT("Upgrade Lv2 (%dW %dC)"), UpW, UpC),
			CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]()
			{
				if (UVillageSubsystem* S = GetSim()) S->TryUpgradeBuilding(SelectedBuildingID);
				RefreshInspector();
			}, 12))->SetPadding(FMargin(0, 8, 0, 2));
	}

	InspectorBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Demolish"), CharterTheme::CrimsonError, CharterTheme::WhiteText, [this]()
	{
		PendingDemolishID = SelectedBuildingID;
		SetOverlay(ECharterOverlay::ConfirmDemolish);
	}, 12))->SetPadding(FMargin(0, 4, 0, 0));

	InspectorBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Close"), CharterTheme::ParchmentDark, CharterTheme::SlateText, [this]()
	{
		SelectedBuildingID = -1;
		bShowAssignList = false;
		RefreshInspector();
	}, 11))->SetPadding(FMargin(0, 4, 0, 0));
}

void UCharterRootHUDWidget::SetOverlay(ECharterOverlay NewOverlay)
{
	ActiveOverlay = NewOverlay;
	if (UVillageSubsystem* Sim = GetSim())
	{
		// Pause modal blocking only for blocking overlays while leaving controls responsive
		const bool bBlocking = (NewOverlay == ECharterOverlay::PauseMenu || NewOverlay == ECharterOverlay::Victory);
		Sim->SetHasBlockingModal(bBlocking);
	}
	RebuildRootLayout();
}

void UCharterRootHUDWidget::CloseOverlay()
{
	ActiveOverlay = ECharterOverlay::None;
	if (UVillageSubsystem* Sim = GetSim())
	{
		Sim->SetHasBlockingModal(false);
	}
	RebuildRootLayout();
	if (!bMainMenuActive)
	{
		TryDrainModalQueue();
	}
}

void UCharterRootHUDWidget::TryDrainModalQueue()
{
	if (ActiveOverlay != ECharterOverlay::None || bMainMenuActive) return;
	UVillageSubsystem* Sim = GetSim();
	if (!Sim) return;

	const EModalEvent Ev = Sim->PopModalQueue();
	switch (Ev)
	{
	case EModalEvent::TutorialIntro:
	case EModalEvent::TutorialControls:
	case EModalEvent::FestivalWindowOpen:
	case EModalEvent::LowMoodWarning:
		ActiveTutorialEvent = Ev;
		SetOverlay(ECharterOverlay::Tutorial);
		break;
	case EModalEvent::PolicyTier1:
		ActivePolicyTier = 1;
		SetOverlay(ECharterOverlay::Policy);
		break;
	case EModalEvent::PolicyTier2:
		ActivePolicyTier = 2;
		SetOverlay(ECharterOverlay::Policy);
		break;
	case EModalEvent::PolicyTier3:
		ActivePolicyTier = 3;
		SetOverlay(ECharterOverlay::Policy);
		break;
	case EModalEvent::SeasonRolloverCard:
		SetOverlay(ECharterOverlay::SeasonCard);
		break;
	case EModalEvent::Victory:
		SetOverlay(ECharterOverlay::Victory);
		break;
	default:
		break;
	}
}

void UCharterRootHUDWidget::BuildActiveOverlay(UCanvasPanel* Root)
{
	UVillageSubsystem* Sim = GetSim();
	if (!Sim) return;

	OverlayBackdrop = MakeCard(CharterTheme::ModalBackdrop, 0.0f, 0.0f);
	if (UCanvasPanelSlot* BkSlot = Root->AddChildToCanvas(OverlayBackdrop))
	{
		BkSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		BkSlot->SetOffsets(FMargin(0));
	}

	UBorder* Card = MakeCard(CharterTheme::ParchmentBg, 28.0f, 22.0f);
	OverlayCardBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Card->SetContent(OverlayCardBox);

	auto AddHeader = [this](const FString& Title)
	{
		OverlayCardBox->AddChildToVerticalBox(MakeText(Title, 20, CharterTheme::SlateText, true))->SetPadding(FMargin(0, 0, 0, 10));
	};

	if (ActiveOverlay == ECharterOverlay::Market)
	{
		AddHeader(TEXT("Village Market (Instant Trades)"));
		for (const FName& TID : Sim->GetAllMarketTradeIDs())
		{
			FMarketTradeRow Row;
			if (!Sim->GetMarketTradeRow(TID, Row)) continue;
			const FString Label = FString::Printf(TEXT("%s  (%d %s -> %d %s)"),
				*Row.DisplayName.ToString(), Row.PayQty, *Row.PayResource.ToString(), Row.ReceiveQty, *Row.ReceiveResource.ToString());
			OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(Label, CharterTheme::ForestAccent, CharterTheme::WhiteText, [this, TID]()
			{
				if (UVillageSubsystem* S = GetSim())
				{
					const ECommandError Err = S->TryMarketTrade(TID);
					if (Err == ECommandError::None)
					{
						if (auto* A = GetAudio()) A->PlaySFX(TEXT("SFX_Coin_Chime"), 0.7f);
					}
				}
				RefreshHUDTexts();
			}, 13))->SetPadding(FMargin(0, 3));
		}
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Close"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 13))->SetPadding(FMargin(0, 10, 0, 0));
	}
	else if (ActiveOverlay == ECharterOverlay::Policy)
	{
		AddHeader(FString::Printf(TEXT("Village Policy — Tier %d"), ActivePolicyTier));
		FName OptA = TEXT("NightMarket"), OptB = TEXT("EarlyRest");
		FString DescA = TEXT("+30% Stall Coins, -10% Crop Yield");
		FString DescB = TEXT("+4 Mood/day on Normal shifts");
		if (ActivePolicyTier == 2)
		{
			OptA = TEXT("ApprenticeShifts"); OptB = TEXT("MasterGuild");
			DescA = TEXT("+1 Worker Slot (prod), -15% global yield");
			DescB = TEXT("+25% global yield, Food tax floor(Pop/4)/day");
		}
		else if (ActivePolicyTier == 3)
		{
			OptA = TEXT("GrandFeast"); OptB = TEXT("SurplusReserve");
			DescA = TEXT("+50% Festival Coin & Prestige rewards");
			DescB = TEXT("Refund 50% of submitted seasonal crop");
		}

		FPolicyRow RowA, RowB;
		Sim->GetPolicyRow(OptA, RowA);
		Sim->GetPolicyRow(OptB, RowB);

		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(
			FString::Printf(TEXT("%s  —  %s"), *RowA.DisplayName.ToString(), *DescA),
			CharterTheme::ForestAccent, CharterTheme::WhiteText, [this, OptA]()
			{
				if (auto* S = GetSim()) S->TrySelectPolicy(OptA);
				CloseOverlay();
			}, 13))->SetPadding(FMargin(0, 4));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(
			FString::Printf(TEXT("%s  —  %s"), *RowB.DisplayName.ToString(), *DescB),
			CharterTheme::BorderBrown, CharterTheme::WhiteText, [this, OptB]()
			{
				if (auto* S = GetSim()) S->TrySelectPolicy(OptB);
				CloseOverlay();
			}, 13))->SetPadding(FMargin(0, 4));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Decide Later"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 12))->SetPadding(FMargin(0, 8, 0, 0));
	}
	else if (ActiveOverlay == ECharterOverlay::Festival)
	{
		const FName FestID = Sim->GetFestivalIDForSeason(Sim->GetSeason());
		FFestivalRow FRow;
		Sim->GetFestivalRow(FestID, FRow);
		const FFestivalRequirements Reqs = Sim->GetFestivalRequirements(FestID);
		AddHeader(FRow.DisplayName.ToString());
		OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Window: Days 5-6 of %s  (Today: Day %d)"),
			*UVillageSubsystem::GetSeasonDisplayName(Sim->GetSeason()), Sim->GetSeasonDay()), 13, CharterTheme::BorderBrown))->SetPadding(FMargin(0, 0, 0, 6));
		if (Reqs.DiscountBps > 0)
		{
			OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Current-Year Discount: -%d%% (%d/3 Festivals)"),
				Reqs.DiscountBps / 100, Sim->GetCurrentYearFestivalsCompleted()), 13, CharterTheme::ForestAccent, true))->SetPadding(FMargin(0, 0, 0, 4));
		}
		if (Reqs.Wood > 0)    OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Wood: %d / %d"), Sim->GetResource(EResourceType::Wood), Reqs.Wood), 14, CharterTheme::SlateText));
		if (Reqs.CropQty > 0) OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("%s: %d / %d"), *UVillageSubsystem::GetResourceDisplayName(Reqs.CropType), Sim->GetResource(Reqs.CropType), Reqs.CropQty), 14, CharterTheme::SlateText));
		if (Reqs.Food > 0)    OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Food: %d / %d"), Sim->GetResource(EResourceType::Food), Reqs.Food), 14, CharterTheme::SlateText));
		if (Reqs.Crafts > 0)  OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Crafts: %d / %d"), Sim->GetResource(EResourceType::Crafts), Reqs.Crafts), 14, CharterTheme::SlateText));
		if (Reqs.Coins > 0)   OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Coins: %d / %d"), Sim->GetResource(EResourceType::Coins), Reqs.Coins), 14, CharterTheme::SlateText));

		const bool bCanSubmit = Sim->IsFestivalWindowOpen() && !Sim->IsFestivalSubmittedThisYear(FestID);
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(
			Sim->IsFestivalSubmittedThisYear(FestID) ? TEXT("Submitted This Year") : TEXT("Submit Festival Order"),
			CharterTheme::ForestAccent, CharterTheme::WhiteText, [this, FestID]()
			{
				if (auto* S = GetSim())
				{
					if (S->TrySubmitFestival(FestID) == ECommandError::None)
					{
						if (auto* A = GetAudio()) A->PlaySFX(TEXT("SFX_Coin_Chime"), 0.8f);
						CloseOverlay();
					}
				}
			}, 14, bCanSubmit))->SetPadding(FMargin(0, 10, 0, 4));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Close"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 13));
	}
	else if (ActiveOverlay == ECharterOverlay::SeasonCard)
	{
		AddHeader(FString::Printf(TEXT("Year %d — %s Begins!"), Sim->GetYear(), *UVillageSubsystem::GetSeasonDisplayName(Sim->GetSeason())));
		OverlayCardBox->AddChildToVerticalBox(MakeText(
			FString::Printf(TEXT("Active Crop: %s   |   Unlocked Tier: %d"),
				*UVillageSubsystem::GetResourceDisplayName(UVillageSubsystem::GetSeasonalCrop(Sim->GetSeason())), Sim->GetUnlockedTier()),
			14, CharterTheme::ForestAccent, true))->SetPadding(FMargin(0, 0, 0, 10));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Continue"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 14));
	}
	else if (ActiveOverlay == ECharterOverlay::Victory)
	{
		AddHeader(TEXT("The Charter Tree Blooms!"));
		OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Victory achieved! Prestige: %d  |  Year %d"),
			Sim->GetResource(EResourceType::Prestige), Sim->GetYear()), 15, CharterTheme::ForestAccent, true))->SetPadding(FMargin(0, 0, 0, 12));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Continue Endless Mode (Year +1)"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]()
		{
			if (auto* S = GetSim()) S->ContinueEndlessMode();
			CloseOverlay();
		}, 14))->SetPadding(FMargin(0, 4));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Main Menu"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]()
		{
			OpenMainMenuMode(true);
		}, 13));
	}
	else if (ActiveOverlay == ECharterOverlay::PauseMenu)
	{
		AddHeader(TEXT("Paused"));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Resume"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 14))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Save Game"), CharterTheme::BorderBrown, CharterTheme::WhiteText, [this]()
		{
			if (GetSim() && GetSim()->DoesSaveExist(UVillageSubsystem::DefaultSaveSlot))
			{
				SetOverlay(ECharterOverlay::ConfirmSaveOverwrite);
			}
			else
			{
				if (auto* S = GetSim()) S->SaveGameToSlot(UVillageSubsystem::DefaultSaveSlot);
				CloseOverlay();
			}
		}, 14))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Load Save"), CharterTheme::BorderBrown, CharterTheme::WhiteText, [this]()
		{
			if (auto* S = GetSim()) S->LoadGameFromSlot(UVillageSubsystem::DefaultSaveSlot);
			CloseOverlay();
		}, 14, Sim->DoesSaveExist(UVillageSubsystem::DefaultSaveSlot)))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Settings"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]() { SetOverlay(ECharterOverlay::Settings); }, 14))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Main Menu"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]() { OpenMainMenuMode(true); }, 14))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Quit"), CharterTheme::CrimsonError, CharterTheme::WhiteText, [this]()
		{
			UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
		}, 14))->SetPadding(FMargin(0, 3));
	}
	else if (ActiveOverlay == ECharterOverlay::Settings)
	{
		AddHeader(TEXT("Audio Settings"));
		UVillageAudioSubsystem* Audio = GetAudio();
		auto AddVolSlider = [this, Audio](const FString& Name, float Initial, TFunction<void(float)> OnVal)
		{
			OverlayCardBox->AddChildToVerticalBox(MakeText(Name, 13, CharterTheme::SlateText, true))->SetPadding(FMargin(0, 6, 0, 2));
			USlider* Sl = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
			Sl->SetValue(Initial);
			UCharterUIAction* Act = NewObject<UCharterUIAction>(this);
			Act->OnFloatChanged = MoveTemp(OnVal);
			ActionProxies.Add(Act);
			Sl->OnValueChanged.AddDynamic(Act, &UCharterUIAction::HandleFloat);
			OverlayCardBox->AddChildToVerticalBox(Sl);
		};
		if (Audio)
		{
			AddVolSlider(TEXT("Master Volume"), Audio->GetMasterVolume(), [Audio](float V) { Audio->SetVolumes(V, Audio->GetMusicVolume(), Audio->GetSFXVolume()); });
			AddVolSlider(TEXT("Music Volume"),  Audio->GetMusicVolume(),  [Audio](float V) { Audio->SetVolumes(Audio->GetMasterVolume(), V, Audio->GetSFXVolume()); });
			AddVolSlider(TEXT("SFX Volume"),    Audio->GetSFXVolume(),    [Audio](float V) { Audio->SetVolumes(Audio->GetMasterVolume(), Audio->GetMusicVolume(), V); });
		}
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Back"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]()
		{
			ActiveOverlay = bMainMenuActive ? ECharterOverlay::None : ECharterOverlay::PauseMenu;
			RebuildRootLayout();
		}, 13))->SetPadding(FMargin(0, 12, 0, 0));
	}
	else if (ActiveOverlay == ECharterOverlay::Credits)
	{
		AddHeader(TEXT("Credits"));
		OverlayCardBox->AddChildToVerticalBox(MakeText(TEXT("The Charter Clearing v2.0 MVP"), 14, CharterTheme::SlateText, true));
		OverlayCardBox->AddChildToVerticalBox(MakeText(TEXT("Built in Unreal Engine 5.9.0 (Win64)"), 13, CharterTheme::BorderBrown))->SetPadding(FMargin(0, 2, 0, 10));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Back"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 13));
	}
	else if (ActiveOverlay == ECharterOverlay::ConfirmDemolish)
	{
		FBuildingState B;
		Sim->GetBuildingByID(PendingDemolishID, B);
		AddHeader(TEXT("Confirm Demolish"));
		OverlayCardBox->AddChildToVerticalBox(MakeText(FString::Printf(TEXT("Demolish %s? Refunds %d Wood."),
			*B.BuildingID.ToString(), B.PaidWoodCost / 2), 14, CharterTheme::SlateText))->SetPadding(FMargin(0, 0, 0, 10));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Yes, Demolish"), CharterTheme::CrimsonError, CharterTheme::WhiteText, [this]()
		{
			if (auto* S = GetSim()) S->TryDemolishBuilding(PendingDemolishID);
			PendingDemolishID = -1;
			SelectedBuildingID = -1;
			CloseOverlay();
		}, 13))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Cancel"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]()
		{
			PendingDemolishID = -1;
			CloseOverlay();
		}, 13));
	}
	else if (ActiveOverlay == ECharterOverlay::ConfirmSaveOverwrite)
	{
		AddHeader(TEXT("Overwrite Save?"));
		OverlayCardBox->AddChildToVerticalBox(MakeText(TEXT("Overwrite existing save in CharterSave_01? (Backup created automatically)"), 14, CharterTheme::SlateText))->SetPadding(FMargin(0, 0, 0, 10));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Overwrite"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]()
		{
			if (auto* S = GetSim()) S->SaveGameToSlot(UVillageSubsystem::DefaultSaveSlot);
			CloseOverlay();
		}, 13))->SetPadding(FMargin(0, 3));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Cancel"), CharterTheme::SlateText, CharterTheme::WhiteText, [this]() { SetOverlay(ECharterOverlay::PauseMenu); }, 13));
	}
	else if (ActiveOverlay == ECharterOverlay::Tutorial)
	{
		FString Title = TEXT("Village Notice");
		FString Body = TEXT("");
		if (ActiveTutorialEvent == EModalEvent::TutorialIntro)
		{
			Title = TEXT("Welcome to The Charter Clearing");
			Body = TEXT("Build a Crop Plot on Ring 1 and assign your animal villagers to start gathering.");
		}
		else if (ActiveTutorialEvent == EModalEvent::TutorialControls)
		{
			Title = TEXT("Simulation Controls");
			Body = TEXT("Press Space to unpause, or press 1, 2, or 3 for 1x, 2x, and 4x speed. A/D or RMB orbits; wheel zooms.");
		}
		else if (ActiveTutorialEvent == EModalEvent::FestivalWindowOpen)
		{
			Title = TEXT("Festival Window Open");
			Body = TEXT("The seasonal Festival Order is open on Days 5-6! Click Festival in the bottom bar to submit.");
		}
		else if (ActiveTutorialEvent == EModalEvent::LowMoodWarning)
		{
			Title = TEXT("Low Village Mood");
			Body = TEXT("Mood has stayed at 0% for 3 days. Switch buildings to Normal shift and ensure villagers are fed.");
		}
		AddHeader(Title);
		UTextBlock* BodyTB = MakeText(Body, 14, CharterTheme::SlateText, false);
		BodyTB->SetAutoWrapText(true);
		OverlayCardBox->AddChildToVerticalBox(BodyTB)->SetPadding(FMargin(0, 0, 0, 12));
		OverlayCardBox->AddChildToVerticalBox(MakeStyledButton(TEXT("Got it"), CharterTheme::ForestAccent, CharterTheme::WhiteText, [this]() { CloseOverlay(); }, 14));
	}

	if (UCanvasPanelSlot* CardSlot = Root->AddChildToCanvas(Card))
	{
		CardSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CardSlot->SetAutoSize(true);
	}
}

void UCharterRootHUDWidget::HandleClockUpdated(int32 Year, ESeason Season, int32 SeasonDay, int32 DayTimeMs)
{
	RefreshHUDTexts();
}

void UCharterRootHUDWidget::HandleEconomyUpdated(const FHUDStateSnapshot& Snapshot)
{
	RefreshHUDTexts();
	RefreshBottomBuildBar();
	RefreshInspector();
}

void UCharterRootHUDWidget::HandleSimSpeedChanged(int32 NewSpeed)
{
	RefreshHUDTexts();
}

void UCharterRootHUDWidget::HandleBuildingSelected(int32 BuildingInstanceID)
{
	SelectedBuildingID = BuildingInstanceID;
	bShowAssignList = false;
	RefreshInspector();
}

void UCharterRootHUDWidget::HandlePauseMenuRequested()
{
	if (ActiveOverlay == ECharterOverlay::None)
	{
		SetOverlay(ECharterOverlay::PauseMenu);
	}
	else
	{
		CloseOverlay();
	}
}

void UCharterRootHUDWidget::HandleModalQueued(EModalEvent Event)
{
	if (!bMainMenuActive && ActiveOverlay == ECharterOverlay::None)
	{
		TryDrainModalQueue();
	}
}

void UCharterRootHUDWidget::HandleToastMessage(const FText& Message, bool bIsError)
{
	if (!ToastBorder || !ToastText) return;
	ToastText->SetText(Message);
	ToastBorder->SetBrushColor(bIsError ? CharterTheme::CrimsonError : CharterTheme::SlateText);
	ToastBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	ToastTimer = 3.2f;
}

void UCharterRootHUDWidget::HandleSeasonChanged(ESeason NewSeason)
{
	RefreshHUDTexts();
	RefreshBottomBuildBar();
}

void UCharterRootHUDWidget::HandleFullStateRestored()
{
	RefreshHUDTexts();
	RefreshBottomBuildBar();
	RefreshInspector();
}
