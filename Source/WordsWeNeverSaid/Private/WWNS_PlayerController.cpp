#include "WWNS_PlayerController.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "WWNSGameUserSettings.h"
#include "WWNSLog.h"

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
