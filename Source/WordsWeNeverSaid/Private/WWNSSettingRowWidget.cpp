#include "WWNSSettingRowWidget.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "WWNSLog.h"
#include "WWNSSettingsMenuWidget.h"

#define LOCTEXT_NAMESPACE "WWNSSettings"

void UWWNSSettingRowWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    SetIsFocusable(true);
    // PrevButton, NextButton and ValueSlider are not focusable (set in
    // WBP_SettingRow), so focus stays on the row.

    PrevButton->OnClicked.AddDynamic(this, &UWWNSSettingRowWidget::HandlePrevClicked);
    NextButton->OnClicked.AddDynamic(this, &UWWNSSettingRowWidget::HandleNextClicked);
    ValueSlider->OnValueChanged.AddDynamic(this, &UWWNSSettingRowWidget::HandleSliderChanged);
}

void UWWNSSettingRowWidget::Setup(UWWNSSettingsMenuWidget* InMenu, int32 InIndex, EWWNSSettingKind InKind,
    const FText& Label, float SliderMin, float SliderMax, float SliderStep)
{
    Menu = InMenu;
    Index = InIndex;
    Kind = InKind;
    LabelText->SetText(Label);

    const bool bChoice = Kind == EWWNSSettingKind::Choice;
    const bool bSlider = Kind == EWWNSSettingKind::Slider;
    PrevButton->SetVisibility(bChoice ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
    NextButton->SetVisibility(bChoice ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
    ValueSlider->SetVisibility(bSlider ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (SliderFrame)
    {
        SliderFrame->SetVisibility(bSlider ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    // Choices centre the value between the arrows; sliders put it after the bar.
    if (UHorizontalBoxSlot* ValueSlot = Cast<UHorizontalBoxSlot>(ValueText->Slot))
    {
        ValueSlot->SetSize(bSlider ? FSlateChildSize(ESlateSizeRule::Automatic) : FSlateChildSize(ESlateSizeRule::Fill));
    }
    ValueText->SetJustification(bSlider ? ETextJustify::Right : ETextJustify::Center);
    ValueText->SetMinDesiredWidth(bSlider ? SliderValueWidth : 0.0f);
    if (bSlider)
    {
        ValueSlider->SetMinValue(SliderMin);
        ValueSlider->SetMaxValue(SliderMax);
        ValueSlider->SetStepSize(SliderStep);
    }
    UpdateLook();
}

void UWWNSSettingRowWidget::Refresh(const FText& NewValueText, float SliderValue, bool bEnabled)
{
    bRowEnabled = bEnabled;
    if (!bCapturingKey)
    {
        ValueText->SetText(NewValueText);
    }
    if (Kind == EWWNSSettingKind::Slider)
    {
        TGuardValue<bool> Guard(bRefreshing, true);
        ValueSlider->SetValue(SliderValue);
    }
    PrevButton->SetIsEnabled(bEnabled);
    NextButton->SetIsEnabled(bEnabled);
    ValueSlider->SetIsEnabled(bEnabled);
    UpdateLook();
}

void UWWNSSettingRowWidget::SetSelected(bool bInSelected)
{
    bSelected = bInSelected;
    if (!bSelected && bCapturingKey)
    {
        CancelKeyCapture();
    }
    UpdateLook();
}

void UWWNSSettingRowWidget::UpdateLook()
{
    const FSlateColor& Color = !bRowEnabled ? DisabledTextColor : (bSelected ? SelectedTextColor : TextColor);
    LabelText->SetColorAndOpacity(Color);
    ValueText->SetColorAndOpacity(Color);
    if (RowBackground)
    {
        RowBackground->SetBrush(bSelected ? SelectedBrush : NormalBrush);
    }
}

void UWWNSSettingRowWidget::BeginKeyCapture()
{
    if (Kind != EWWNSSettingKind::Key || !bRowEnabled)
    {
        return;
    }
    bCapturingKey = true;
    ValueText->SetText(LOCTEXT("PressAKey", "Press a key…"));
    SetKeyboardFocus();
}

void UWWNSSettingRowWidget::CancelKeyCapture()
{
    bCapturingKey = false;
    if (Menu)
    {
        Menu->StepValue(Index, 0); // refreshes the shown key
    }
}

void UWWNSSettingRowWidget::FinishKeyCapture(const FKey& Key)
{
    bCapturingKey = false;
    if (Menu)
    {
        Menu->SetCapturedKey(Index, Key);
    }
}

FReply UWWNSSettingRowWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (bCapturingKey)
    {
        const FKey Key = InKeyEvent.GetKey();
        if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
        {
            CancelKeyCapture();
        }
        else if (!Key.IsGamepadKey())
        {
            FinishKeyCapture(Key);
        }
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UWWNSSettingRowWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    UE_LOG(LogWWNSPlayer, Verbose, TEXT("Setting row %d key %s"), Index, *Key.ToString());
    const bool bLeft = Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
    const bool bRight = Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
    const bool bAccept = Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
    const bool bUp = Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up;
    const bool bDown = Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down;

    // Focusable widgets turn arrow keys into Slate navigation before they
    // can bubble to the menu, so the row moves the selection itself.
    if (Menu && (bUp || bDown))
    {
        Menu->SelectRow(FMath::Clamp(Index + (bUp ? -1 : 1), 0, Menu->GetRowCount() - 1));
        return FReply::Handled();
    }

    if (Menu && bRowEnabled)
    {
        if (bLeft || bRight)
        {
            if (Kind != EWWNSSettingKind::Key)
            {
                Menu->StepValue(Index, bLeft ? -1 : 1);
            }
            return FReply::Handled();
        }
        if (bAccept)
        {
            if (Kind == EWWNSSettingKind::Key)
            {
                BeginKeyCapture();
            }
            else if (Kind == EWWNSSettingKind::Choice)
            {
                Menu->StepValue(Index, 1);
            }
            return FReply::Handled();
        }
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UWWNSSettingRowWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (bCapturingKey)
    {
        FinishKeyCapture(InMouseEvent.GetEffectingButton());
        return FReply::Handled();
    }
    if (Menu)
    {
        Menu->SelectRow(Index);
    }
    if (Kind == EWWNSSettingKind::Key && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        BeginKeyCapture();
        return FReply::Handled();
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UWWNSSettingRowWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    if (Menu && !bCapturingKey)
    {
        Menu->SelectRow(Index);
    }
}

FReply UWWNSSettingRowWidget::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
    if (Menu)
    {
        Menu->SelectRow(Index);
    }
    return Super::NativeOnFocusReceived(InGeometry, InFocusEvent);
}

void UWWNSSettingRowWidget::HandlePrevClicked()
{
    if (Menu)
    {
        Menu->SelectRow(Index);
        Menu->StepValue(Index, -1);
    }
}

void UWWNSSettingRowWidget::HandleNextClicked()
{
    if (Menu)
    {
        Menu->SelectRow(Index);
        Menu->StepValue(Index, 1);
    }
}

void UWWNSSettingRowWidget::HandleSliderChanged(float Value)
{
    if (Menu && !bRefreshing)
    {
        Menu->SetSliderValue(Index, Value);
    }
}

#undef LOCTEXT_NAMESPACE
