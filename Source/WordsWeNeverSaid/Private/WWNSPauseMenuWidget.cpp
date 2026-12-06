#include "WWNSPauseMenuWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WWNSLog.h"
#include "WWNSSettingsMenuWidget.h"

void UWWNSPauseMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    ResumeButton->OnClicked.AddDynamic(this, &UWWNSPauseMenuWidget::HandleResumeClicked);
    SettingsButton->OnClicked.AddDynamic(this, &UWWNSPauseMenuWidget::HandleSettingsClicked);
    QuitButton->OnClicked.AddDynamic(this, &UWWNSPauseMenuWidget::HandleQuitClicked);
    LeaveMainMenuButton->OnClicked.AddDynamic(this, &UWWNSPauseMenuWidget::HandleLeaveMainMenuClicked);
    LeaveQuitButton->OnClicked.AddDynamic(this, &UWWNSPauseMenuWidget::HandleLeaveQuitClicked);
    LeaveCancelButton->OnClicked.AddDynamic(this, &UWWNSPauseMenuWidget::HandleLeaveCancelClicked);

    for (UButton* Button : GetMenuButtons())
    {
        BaseStyles.Add(Button, Button->GetStyle());
    }
    for (UButton* Button : GetPromptButtons())
    {
        BaseStyles.Add(Button, Button->GetStyle());
    }
}

void UWWNSPauseMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    LinkRow(GetMenuButtons(), true);
    LinkRow(GetPromptButtons(), false);

    bLeaving = false;
    bPromptOpen = false;
    ArmedBackKey = EKeys::Invalid;
    LastHovered.Reset();
    LeavePrompt->SetVisibility(ESlateVisibility::Collapsed);
    if (MenuColumn)
    {
        MenuColumn->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    }

    FadeElapsed = 0.0f;
    SetRenderOpacity(FadeInTime > 0.0f ? 0.0f : 1.0f);

    SelectedButton = ResumeButton;
    ApplySelectedLook();
    ResumeButton->SetKeyboardFocus();
}

void UWWNSPauseMenuWidget::NativeDestruct()
{
    if (SettingsMenu)
    {
        SettingsMenu->OnClosed.RemoveDynamic(this, &UWWNSPauseMenuWidget::HandleSettingsClosed);
        SettingsMenu->RemoveFromParent();
        SettingsMenu = nullptr;
    }
    Super::NativeDestruct();
}

void UWWNSPauseMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (FadeInTime > 0.0f && FadeElapsed < FadeInTime)
    {
        FadeElapsed = FMath::Min(FadeElapsed + InDeltaTime, FadeInTime);
        SetRenderOpacity(FMath::SmoothStep(0.0f, 1.0f, FadeElapsed / FadeInTime));
    }

    UpdateSelection();
}

UWWNSPauseMenuWidget::FButtonRow UWWNSPauseMenuWidget::GetMenuButtons() const
{
    return { ResumeButton.Get(), SettingsButton.Get(), QuitButton.Get() };
}

UWWNSPauseMenuWidget::FButtonRow UWWNSPauseMenuWidget::GetPromptButtons() const
{
    return { LeaveMainMenuButton.Get(), LeaveQuitButton.Get(), LeaveCancelButton.Get() };
}

UWWNSPauseMenuWidget::FButtonRow UWWNSPauseMenuWidget::GetActiveButtons() const
{
    return bPromptOpen ? GetPromptButtons() : GetMenuButtons();
}

void UWWNSPauseMenuWidget::LinkRow(const FButtonRow& Row, bool bVertical)
{
    const EUINavigation Back = bVertical ? EUINavigation::Up : EUINavigation::Left;
    const EUINavigation Forward = bVertical ? EUINavigation::Down : EUINavigation::Right;
    const EUINavigation CrossA = bVertical ? EUINavigation::Left : EUINavigation::Up;
    const EUINavigation CrossB = bVertical ? EUINavigation::Right : EUINavigation::Down;

    for (int32 Index = 0; Index < Row.Num(); ++Index)
    {
        UButton* Button = Row[Index];
        UButton* Previous = Row.IsValidIndex(Index - 1) ? Row[Index - 1] : nullptr;
        UButton* Next = Row.IsValidIndex(Index + 1) ? Row[Index + 1] : nullptr;

        for (const EUINavigation Direction : { Back, EUINavigation::Previous })
        {
            if (Previous)
            {
                Button->SetNavigationRuleExplicit(Direction, Previous);
            }
            else
            {
                Button->SetNavigationRuleBase(Direction, EUINavigationRule::Stop);
            }
        }
        for (const EUINavigation Direction : { Forward, EUINavigation::Next })
        {
            if (Next)
            {
                Button->SetNavigationRuleExplicit(Direction, Next);
            }
            else
            {
                Button->SetNavigationRuleBase(Direction, EUINavigationRule::Stop);
            }
        }
        Button->SetNavigationRuleBase(CrossA, EUINavigationRule::Stop);
        Button->SetNavigationRuleBase(CrossB, EUINavigationRule::Stop);
    }
}

void UWWNSPauseMenuWidget::SetCloseKeys(const TArray<FKey>& Keys)
{
    CloseKeys = Keys;
}

bool UWWNSPauseMenuWidget::IsBackKey(const FKey& Key) const
{
    return Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || CloseKeys.Contains(Key);
}

FReply UWWNSPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    if (IsBackKey(Key))
    {
        if (!InKeyEvent.IsRepeat())
        {
            ArmedBackKey = Key;
        }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UWWNSPauseMenuWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    if (IsBackKey(Key))
    {
        const bool bArmed = ArmedBackKey == Key;
        ArmedBackKey = EKeys::Invalid;
        if (bArmed)
        {
            HandleBack();
        }
        return FReply::Handled();
    }
    return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

void UWWNSPauseMenuWidget::HandleBack()
{
    if (bLeaving || SettingsMenu)
    {
        return;
    }
    if (bPromptOpen)
    {
        ShowLeavePrompt(false);
        return;
    }
    RequestResume();
}

void UWWNSPauseMenuWidget::UpdateSelection()
{
    if (bLeaving || SettingsMenu || !IsVisible())
    {
        return;
    }

    const FButtonRow Active = GetActiveButtons();

    UButton* Hovered = nullptr;
    for (UButton* Button : Active)
    {
        if (Button->IsHovered())
        {
            Hovered = Button;
            break;
        }
    }
    if (Hovered != LastHovered.Get())
    {
        LastHovered = Hovered;
        if (Hovered)
        {
            Hovered->SetKeyboardFocus();
        }
    }

    UButton* Focused = nullptr;
    for (UButton* Button : Active)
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
            ApplySelectedLook();
        }
        return;
    }

    if (!Active.Contains(SelectedButton.Get()))
    {
        SelectedButton = Active[0];
        ApplySelectedLook();
    }
    SelectedButton->SetKeyboardFocus();
}

void UWWNSPauseMenuWidget::ApplySelectedLook()
{
    for (const TPair<TObjectPtr<UButton>, FButtonStyle>& Pair : BaseStyles)
    {
        UButton* Button = Pair.Key;
        const bool bSelected = Button == SelectedButton;

        FButtonStyle Style = Pair.Value;
        if (bSelected)
        {
            Style.Normal = Pair.Value.Hovered;
        }
        Button->SetStyle(Style);

        if (UTextBlock* Label = Cast<UTextBlock>(Button->GetContent()))
        {
            Label->SetColorAndOpacity(bSelected ? SelectedLabelColor : LabelColor);
        }
    }
}

void UWWNSPauseMenuWidget::SelectButton(UButton* Button)
{
    if (!Button || bLeaving || !GetActiveButtons().Contains(Button))
    {
        return;
    }
    SelectedButton = Button;
    ApplySelectedLook();
    Button->SetKeyboardFocus();
}

void UWWNSPauseMenuWidget::RequestResume()
{
    if (bLeaving)
    {
        return;
    }
    OnResumeRequested.Broadcast();
}

void UWWNSPauseMenuWidget::OpenSettings()
{
    if (bLeaving || SettingsMenu)
    {
        return;
    }
    if (!SettingsMenuClass)
    {
        UE_LOG(LogWWNSUI, Warning, TEXT("%s: Settings Menu Class is not set"), *GetName());
        return;
    }

    UE_LOG(LogWWNSUI, Log, TEXT("Pause menu: settings opened"));
    SettingsMenu = CreateWidget<UWWNSSettingsMenuWidget>(GetOwningPlayer(), SettingsMenuClass);
    SettingsMenu->OnClosed.AddDynamic(this, &UWWNSPauseMenuWidget::HandleSettingsClosed);
    SetVisibility(ESlateVisibility::Collapsed);
    SettingsMenu->AddToViewport(ViewportZOrder + 1);
}

void UWWNSPauseMenuWidget::HandleSettingsClosed()
{
    UE_LOG(LogWWNSUI, Log, TEXT("Pause menu: settings closed"));
    if (SettingsMenu)
    {
        SettingsMenu->OnClosed.RemoveDynamic(this, &UWWNSPauseMenuWidget::HandleSettingsClosed);
        SettingsMenu = nullptr;
    }
    ArmedBackKey = EKeys::Invalid;
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    SelectButton(SettingsButton);
}

void UWWNSPauseMenuWidget::ShowLeavePrompt(bool bShow)
{
    if (bLeaving || bPromptOpen == bShow)
    {
        return;
    }
    bPromptOpen = bShow;
    LastHovered.Reset();
    LeavePrompt->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (MenuColumn)
    {
        MenuColumn->SetVisibility(bShow ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);
    }
    SelectButton(bShow ? LeaveCancelButton : QuitButton);
}

void UWWNSPauseMenuWidget::ReturnToMainMenu()
{
    if (bLeaving)
    {
        return;
    }
    if (MainMenuLevel.IsNull())
    {
        UE_LOG(LogWWNSUI, Warning, TEXT("%s: Main Menu Level is not set"), *GetName());
        return;
    }

    UE_LOG(LogWWNSUI, Log, TEXT("Pause menu: returning to %s"), *MainMenuLevel.ToString());
    bLeaving = true;
    UGameplayStatics::SetGamePaused(this, false);
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->SetShowMouseCursor(false);
        PC->DisableInput(PC);
        if (APawn* Pawn = PC->GetPawn())
        {
            Pawn->DisableInput(PC);
        }
    }
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, MainMenuLevel);
}

void UWWNSPauseMenuWidget::QuitGame()
{
    if (bLeaving)
    {
        return;
    }
    UE_LOG(LogWWNSUI, Log, TEXT("Pause menu: quitting the game"));
    bLeaving = true;
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UWWNSPauseMenuWidget::HandleResumeClicked()
{
    RequestResume();
}

void UWWNSPauseMenuWidget::HandleSettingsClicked()
{
    OpenSettings();
}

void UWWNSPauseMenuWidget::HandleQuitClicked()
{
    ShowLeavePrompt(true);
}

void UWWNSPauseMenuWidget::HandleLeaveMainMenuClicked()
{
    ReturnToMainMenu();
}

void UWWNSPauseMenuWidget::HandleLeaveQuitClicked()
{
    QuitGame();
}

void UWWNSPauseMenuWidget::HandleLeaveCancelClicked()
{
    ShowLeavePrompt(false);
}
