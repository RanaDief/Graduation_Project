#include "WWNS_PlayerController.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/HUD.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "SaveCoordinationSubsystem.h"
#include "Widgets/SViewport.h"
#include "WWNSEmotionalPressureSubsystem.h"
#include "WWNSGameUserSettings.h"
#include "WWNSLog.h"
#include "WWNSPauseMenuWidget.h"

void AWWNS_PlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (!IsLocalController())
    {
        return;
    }

    if (!DefaultMappingContext)
    {
        UE_LOG(LogWWNSPlayer, Warning,
            TEXT("%s has no DefaultMappingContext; the player cannot move or look."),
            *GetName());
    }

    // Player settings: audio for this world, and the player's rebound keys,
    // which must be registered before the contexts are added.
    if (UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get())
    {
        Settings->AutoDetectQualityOnFirstRun();
        Settings->ApplyCustomSettings(this);
    }
    UWWNSGameUserSettings::RegisterRebindableContexts(GetLocalPlayer());

    // Nothing was active before, so there is no previous mode to clear.
    ApplyMappingContexts(ControlMode);
    ApplyInputMode();

    if (SystemMappingContext)
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        {
            Subsystem->AddMappingContext(SystemMappingContext, SystemContextPriority);
        }
    }
}

void AWWNS_PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (PauseMenu)
    {
        PauseMenu->OnResumeRequested.RemoveDynamic(this, &AWWNS_PlayerController::HandlePauseMenuResume);
        PauseMenu->RemoveFromParent();
        PauseMenu = nullptr;
    }
    bPauseMenuOpen = false;
    Super::EndPlay(EndPlayReason);
}

void AWWNS_PlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();

    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (Input && PauseAction)
    {
        Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AWWNS_PlayerController::TogglePauseMenu);
    }
}

bool AWWNS_PlayerController::CanOpenPauseMenu() const
{
    if (!IsLocalController() || !PauseMenuClass || bPauseMenuOpen)
    {
        return false;
    }
    const UWorld* World = GetWorld();
    if (!World || World->IsPaused())
    {
        return false;
    }
    const UGameInstance* GameInstance = GetGameInstance();
    if (!GameInstance)
    {
        return false;
    }
    const UWWNSEmotionalPressureSubsystem* Pressure = GameInstance->GetSubsystem<UWWNSEmotionalPressureSubsystem>();
    if (Pressure && Pressure->IsCollapsing())
    {
        return false;
    }
    const USaveCoordinationSubsystem* Saves = GameInstance->GetSubsystem<USaveCoordinationSubsystem>();
    return !Saves || !Saves->IsBusy();
}

void AWWNS_PlayerController::TogglePauseMenu()
{
    if (bPauseMenuOpen)
    {
        ClosePauseMenu();
    }
    else
    {
        OpenPauseMenu();
    }
}

bool AWWNS_PlayerController::OpenPauseMenu()
{
    if (!CanOpenPauseMenu())
    {
        return false;
    }

    UWWNSPauseMenuWidget* Menu = CreateWidget<UWWNSPauseMenuWidget>(this, PauseMenuClass);
    if (!Menu)
    {
        return false;
    }
    if (!UGameplayStatics::SetGamePaused(this, true))
    {
        UE_LOG(LogWWNSPlayer, Warning, TEXT("Pause refused by the game mode."));
        return false;
    }

    const ULocalPlayer* LocalPlayer = GetLocalPlayer();
    UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
    if (Viewport)
    {
        bIgnoreInputBeforePause = Viewport->IgnoreInput();
        CaptureModeBeforePause = Viewport->GetMouseCaptureMode();
        LockModeBeforePause = Viewport->GetMouseLockMode();
        bHideCursorDuringCaptureBeforePause = Viewport->HideCursorDuringCapture();
    }
    bCursorBeforePause = ShouldShowMouseCursor();
    FocusBeforePause = FSlateApplication::Get().GetKeyboardFocusedWidget();

    TArray<FKey> CloseKeys;
    if (PauseAction && LocalPlayer)
    {
        if (const UEnhancedInputLocalPlayerSubsystem* Subsystem =
            ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
        {
            CloseKeys = Subsystem->QueryKeysMappedToAction(PauseAction);
        }
    }

    bPauseMenuOpen = true;
    PauseMenu = Menu;

    AHUD* HUD = GetHUD();
    if (HUD && HUD->bShowHUD)
    {
        HUD->bShowHUD = false;
        bPauseHidHUD = true;
    }

    FlushPressedKeys();
    FInputModeUIOnly InputMode;
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(InputMode);
    SetShowMouseCursor(true);

    Menu->SetCloseKeys(CloseKeys);
    Menu->OnResumeRequested.AddDynamic(this, &AWWNS_PlayerController::HandlePauseMenuResume);
    Menu->AddToViewport(UWWNSPauseMenuWidget::ViewportZOrder);

    UE_LOG(LogWWNSPlayer, Log, TEXT("Pause menu opened."));
    OnPauseMenuChanged.Broadcast(true);
    return true;
}

void AWWNS_PlayerController::ClosePauseMenu()
{
    if (!bPauseMenuOpen)
    {
        return;
    }
    bPauseMenuOpen = false;

    if (PauseMenu)
    {
        PauseMenu->OnResumeRequested.RemoveDynamic(this, &AWWNS_PlayerController::HandlePauseMenuResume);
        PauseMenu->RemoveFromParent();
        PauseMenu = nullptr;
    }

    UGameplayStatics::SetGamePaused(this, false);

    if (bPauseHidHUD)
    {
        if (AHUD* HUD = GetHUD())
        {
            HUD->bShowHUD = true;
        }
        bPauseHidHUD = false;
    }

    FlushPressedKeys();
    RestoreInputAfterPause();

    UE_LOG(LogWWNSPlayer, Log, TEXT("Pause menu closed."));
    OnPauseMenuChanged.Broadcast(false);
}

void AWWNS_PlayerController::HandlePauseMenuResume()
{
    ClosePauseMenu();
}

void AWWNS_PlayerController::RestoreInputAfterPause()
{
    const TSharedPtr<SWidget> OldFocus = FocusBeforePause.Pin();
    FocusBeforePause.Reset();

    const ULocalPlayer* LocalPlayer = GetLocalPlayer();
    UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
    const TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;

    if (!Viewport || !OldFocus.IsValid() || OldFocus == ViewportWidget)
    {
        ApplyInputMode();
        return;
    }

    Viewport->SetIgnoreInput(bIgnoreInputBeforePause);
    Viewport->SetMouseCaptureMode(CaptureModeBeforePause);
    Viewport->SetMouseLockMode(LockModeBeforePause);
    Viewport->SetHideCursorDuringCapture(bHideCursorDuringCaptureBeforePause);
    SetShowMouseCursor(bCursorBeforePause);

    FSlateApplication& Slate = FSlateApplication::Get();
    if (!Slate.SetKeyboardFocus(OldFocus, EFocusCause::SetDirectly))
    {
        ApplyInputMode();
    }
}

void AWWNS_PlayerController::SetControlMode(EWWNSControlMode NewMode)
{
    if (NewMode == ControlMode)
    {
        return;
    }

    const EWWNSControlMode PreviousMode = ControlMode;
    ControlMode = NewMode;

    ApplyMappingContexts(PreviousMode);
    ApplyInputMode();

    UE_LOG(LogWWNSPlayer, Log, TEXT("Control mode: %s -> %s"),
        *UEnum::GetValueAsString(PreviousMode),
        *UEnum::GetValueAsString(NewMode));

    OnControlModeChanged.Broadcast(NewMode, PreviousMode);
}

void AWWNS_PlayerController::WWNSControlMode(const FString& ModeName)
{
    const int64 Value = StaticEnum<EWWNSControlMode>()->GetValueByNameString(ModeName);
    if (Value == INDEX_NONE)
    {
        UE_LOG(LogWWNSPlayer, Warning,
            TEXT("Unknown control mode '%s'. Use Exploration, Inspection or Puzzle."),
            *ModeName);
        return;
    }
    SetControlMode(static_cast<EWWNSControlMode>(Value));
}

UInputMappingContext* AWWNS_PlayerController::GetModeContext(EWWNSControlMode Mode) const
{
    switch (Mode)
    {
    case EWWNSControlMode::Exploration: return DefaultMappingContext;
    case EWWNSControlMode::Inspection:  return InspectionMappingContext;
    case EWWNSControlMode::Puzzle:      return PuzzleMappingContext;
    }
    return nullptr;
}

void AWWNS_PlayerController::ApplyMappingContexts(EWWNSControlMode PreviousMode)
{
    UEnhancedInputLocalPlayerSubsystem* Subsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (!Subsystem)
    {
        return;
    }

    if (UInputMappingContext* Previous = GetModeContext(PreviousMode))
    {
        Subsystem->RemoveMappingContext(Previous);
    }

    UInputMappingContext* Current = GetModeContext(ControlMode);
    if (!Current)
    {
        UE_LOG(LogWWNSPlayer, Warning,
            TEXT("%s has no mapping context for %s; no controls are active."),
            *GetName(), *UEnum::GetValueAsString(ControlMode));
        return;
    }

    const int32 Priority = ControlMode == EWWNSControlMode::Exploration
        ? DefaultContextPriority
        : ModeContextPriority;
    Subsystem->AddMappingContext(Current, Priority);
}

void AWWNS_PlayerController::ApplyInputMode()
{
    if (bPauseMenuOpen)
    {
        return;
    }
    if (ControlMode == EWWNSControlMode::Puzzle)
    {
        // The cursor picks puzzle pieces, so it stays visible and free.
        FInputModeGameAndUI InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetHideCursorDuringCapture(false);
        SetInputMode(InputMode);
        SetShowMouseCursor(true);
    }
    else
    {
        // Exploration and Inspection both read raw mouse movement.
        SetInputMode(FInputModeGameOnly());
        SetShowMouseCursor(false);
    }
}
