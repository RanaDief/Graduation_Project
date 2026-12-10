#include "WWNSMenuPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "WWNSGameUserSettings.h"
#include "WWNSLog.h"

void AWWNSMenuPlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (!IsLocalController())
    {
        return;
    }

    if (UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get())
    {
        Settings->AutoDetectQualityOnFirstRun();
        Settings->ApplyCustomSettings(this);
    }

    FInputModeUIOnly InputMode;
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(InputMode);
    SetShowMouseCursor(true);

    if (!MenuWidgetClass)
    {
        UE_LOG(LogWWNSPlayer, Warning, TEXT("%s: Menu Widget Class is not set"), *GetName());
        return;
    }

    // Added after the input mode so the widget's own focus (first button) wins.
    MenuWidget = CreateWidget<UUserWidget>(this, MenuWidgetClass);
    MenuWidget->AddToViewport();
}
