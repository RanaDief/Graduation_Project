#include "WWNSMainMenuWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SaveCoordinationSubsystem.h"
#include "WWNSLog.h"
#include "WWNSSettingsMenuWidget.h"

void UWWNSMainMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    NewGameButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleNewGameClicked);
    ContinueButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleContinueClicked);
    OptionsButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleOptionsClicked);
    QuitButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleQuitClicked);

    NewGameButton->OnHovered.AddDynamic(this, &UWWNSMainMenuWidget::HandleNewGameHovered);
    ContinueButton->OnHovered.AddDynamic(this, &UWWNSMainMenuWidget::HandleContinueHovered);
    OptionsButton->OnHovered.AddDynamic(this, &UWWNSMainMenuWidget::HandleOptionsHovered);
    QuitButton->OnHovered.AddDynamic(this, &UWWNSMainMenuWidget::HandleQuitHovered);

    for (UButton* Button : GetButtons())
    {
        BaseStyles.Add(Button, Button->GetStyle());
    }
}

TArray<UButton*, TInlineAllocator<4>> UWWNSMainMenuWidget::GetButtons() const
{
    return { NewGameButton.Get(), ContinueButton.Get(), OptionsButton.Get(), QuitButton.Get() };
}

void UWWNSMainMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    bLeaving = false;
    ContinueButton->SetIsEnabled(CanContinue());

    FadeElapsed = 0.0f;
    SetRenderOpacity(FadeInTime > 0.0f ? 0.0f : 1.0f);

    SelectedButton = nullptr;
    ApplySelectedLook(nullptr);
    FocusFirstButton();
}

void UWWNSMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (FadeInTime > 0.0f && FadeElapsed < FadeInTime)
    {
        FadeElapsed = FMath::Min(FadeElapsed + InDeltaTime, FadeInTime);
        SetRenderOpacity(FMath::SmoothStep(0.0f, 1.0f, FadeElapsed / FadeInTime));
    }

    UpdateSelection();
}

void UWWNSMainMenuWidget::UpdateSelection()
{
    UButton* Focused = nullptr;
    for (UButton* Button : GetButtons())
    {
        if (Button->HasKeyboardFocus())
        {
            Focused = Button;
            break;
        }
    }

    if (Focused)
    {
        if (Focused != SelectedButton)
        {
            SelectedButton = Focused;
            ApplySelectedLook(Focused);
        }
    }
    else if (!bLeaving && SelectedButton && SelectedButton->GetIsEnabled()
        && GetVisibility() != ESlateVisibility::Collapsed && GetVisibility() != ESlateVisibility::Hidden)
    {
        // A click on the background took focus away; keep the menu usable
        // from the keyboard. A menu opened on top should hide this one.
        SelectedButton->SetKeyboardFocus();
    }
}

void UWWNSMainMenuWidget::ApplySelectedLook(UButton* Selected)
{
    for (UButton* Button : GetButtons())
    {
        const FButtonStyle* Base = BaseStyles.Find(Button);
        if (!Base)
        {
            continue;
        }

        const bool bSelected = Button == Selected;
        FButtonStyle Style = *Base;
        if (bSelected)
        {
            Style.Normal = Base->Hovered;
        }
        Button->SetStyle(Style);

        if (UTextBlock* Label = Cast<UTextBlock>(Button->GetContent()))
        {
            Label->SetColorAndOpacity(bSelected ? SelectedLabelColor : LabelColor);
        }
    }
}

void UWWNSMainMenuWidget::SelectButton(UButton* Button)
{
    if (Button && Button->GetIsEnabled() && !bLeaving)
    {
        Button->SetKeyboardFocus();
        UpdateSelection();
    }
}

bool UWWNSMainMenuWidget::CanContinue_Implementation() const
{
    const USaveCoordinationSubsystem* Saves = GetSaves();
    return Saves && Saves->DoesSaveExist();
}

USaveCoordinationSubsystem* UWWNSMainMenuWidget::GetSaves() const
{
    const UGameInstance* GameInstance = GetGameInstance();
    return GameInstance ? GameInstance->GetSubsystem<USaveCoordinationSubsystem>() : nullptr;
}

void UWWNSMainMenuWidget::LeaveMenu()
{
    bLeaving = true;

    // The gameplay controller sets its own input mode on BeginPlay; this
    // just stops the menu holding the cursor during the load.
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->SetShowMouseCursor(false);
    }
}

void UWWNSMainMenuWidget::ContinueGame()
{
    USaveCoordinationSubsystem* Saves = GetSaves();
    if (bLeaving || !Saves || !Saves->DoesSaveExist())
    {
        return;
    }
    UE_LOG(LogWWNSProgression, Log, TEXT("Continue: loading the saved game"));
    LeaveMenu();
    Saves->OnLoadCompleted.AddUniqueDynamic(this, &UWWNSMainMenuWidget::HandleContinueLoaded);
    Saves->ContinueGame();
}

void UWWNSMainMenuWidget::HandleContinueLoaded(bool bSuccess)
{
    if (USaveCoordinationSubsystem* Saves = GetSaves())
    {
        Saves->OnLoadCompleted.RemoveDynamic(this, &UWWNSMainMenuWidget::HandleContinueLoaded);
    }
    if (bSuccess)
    {
        return; // the saved level is opening
    }

    // Unreadable save: give the menu back.
    bLeaving = false;
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetInputMode(FInputModeUIOnly());
        PC->SetShowMouseCursor(true);
    }
    ContinueButton->SetIsEnabled(false);
    FocusFirstButton();
}

void UWWNSMainMenuWidget::FocusFirstButton()
{
    for (UButton* Button : GetButtons())
    {
        if (Button && Button->GetIsEnabled())
        {
            SelectButton(Button);
            return;
        }
    }
}

void UWWNSMainMenuWidget::StartNewGame()
{
    if (bLeaving)
    {
        return;
    }
    if (NewGameLevel.IsNull())
    {
        UE_LOG(LogWWNSProgression, Warning, TEXT("%s: New Game Level is not set"), *GetName());
        return;
    }

    UE_LOG(LogWWNSProgression, Log, TEXT("New game: opening %s"), *NewGameLevel.ToString());
    LeaveMenu();
    if (USaveCoordinationSubsystem* Saves = GetSaves())
    {
        Saves->StartNewGame();
    }

    UGameplayStatics::OpenLevelBySoftObjectPtr(this, NewGameLevel);
}

void UWWNSMainMenuWidget::QuitGame()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UWWNSMainMenuWidget::HandleNewGameHovered()
{
    SelectButton(NewGameButton);
}

void UWWNSMainMenuWidget::HandleContinueHovered()
{
    SelectButton(ContinueButton);
}

void UWWNSMainMenuWidget::HandleOptionsHovered()
{
    SelectButton(OptionsButton);
}

void UWWNSMainMenuWidget::HandleQuitHovered()
{
    SelectButton(QuitButton);
}

void UWWNSMainMenuWidget::HandleNewGameClicked()
{
    StartNewGame();
}

void UWWNSMainMenuWidget::HandleContinueClicked()
{
    OnContinueRequested();
    ContinueGame();
}

void UWWNSMainMenuWidget::HandleOptionsClicked()
{
    UE_LOG(LogWWNSProgression, Log, TEXT("Options requested"));
    OpenSettings();
    OnOptionsRequested();
}

void UWWNSMainMenuWidget::OpenSettings()
{
    if (!SettingsMenuClass || SettingsMenu)
    {
        return;
    }
    SettingsMenu = CreateWidget<UWWNSSettingsMenuWidget>(GetOwningPlayer(), SettingsMenuClass);
    SettingsMenu->OnClosed.AddDynamic(this, &UWWNSMainMenuWidget::HandleSettingsClosed);
    SetVisibility(ESlateVisibility::Collapsed);
    SettingsMenu->AddToViewport(1);
}

void UWWNSMainMenuWidget::HandleSettingsClosed()
{
    SettingsMenu = nullptr;
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    SelectButton(OptionsButton);
}

void UWWNSMainMenuWidget::HandleQuitClicked()
{
    QuitGame();
}
