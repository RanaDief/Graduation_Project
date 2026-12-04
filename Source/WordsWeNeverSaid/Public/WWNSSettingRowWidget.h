#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "WWNSSettingRowWidget.generated.h"

class UBorder;
class UButton;
class USlider;
class UTextBlock;
class UWWNSSettingsMenuWidget;

UENUM(BlueprintType)
enum class EWWNSSettingKind : uint8
{
    Choice,
    Slider,
    Key,
};

/**
 * One line of the settings menu: a label and a value the player changes.
 * Layout lives in WBP_SettingRow, which needs LabelText, ValueText,
 * PrevButton, NextButton and ValueSlider; the menu shows the parts the
 * row's kind uses.
 *
 * Keyboard/gamepad: left/right change the value, Enter on a key row waits
 * for the new key (Escape cancels). The mouse selects rows by hovering.
 */
UCLASS(Abstract)
class WORDSWENEVERSAID_API UWWNSSettingRowWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting Row|Style")
    FSlateBrush NormalBrush;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting Row|Style")
    FSlateBrush SelectedBrush;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting Row|Style")
    FSlateColor TextColor = FSlateColor(FLinearColor(0.47f, 0.39f, 0.30f));

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting Row|Style")
    FSlateColor SelectedTextColor = FSlateColor(FLinearColor(0.86f, 0.70f, 0.50f));

    /** Width kept for a slider's value text, so the bar does not jump as it changes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting Row|Style")
    float SliderValueWidth = 80.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting Row|Style")
    FSlateColor DisabledTextColor = FSlateColor(FLinearColor(0.12f, 0.10f, 0.08f));

    /** Called by the menu when the row is created. */
    void Setup(UWWNSSettingsMenuWidget* InMenu, int32 InIndex, EWWNSSettingKind InKind, const FText& Label,
        float SliderMin, float SliderMax, float SliderStep);

    /** Updates the shown value. Slider value is the raw setting value. */
    void Refresh(const FText& ValueText, float SliderValue, bool bEnabled);

    void SetSelected(bool bSelected);

    /** False when the bound widgets are missing (the editor's thumbnail renderer builds incomplete trees). */
    bool IsComplete() const { return LabelText && ValueText && PrevButton && NextButton && ValueSlider; }
    bool IsCapturingKey() const { return bCapturingKey; }
    void BeginKeyCapture();
    void CancelKeyCapture();
    int32 GetIndex() const { return Index; }

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidget))
    TObjectPtr<UTextBlock> LabelText;

    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidget))
    TObjectPtr<UTextBlock> ValueText;

    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidget))
    TObjectPtr<UButton> PrevButton;

    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidget))
    TObjectPtr<UButton> NextButton;

    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidget))
    TObjectPtr<USlider> ValueSlider;

    /** Optional: background drawn with NormalBrush / SelectedBrush. */
    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidgetOptional))
    TObjectPtr<UBorder> RowBackground;

    /** Optional: decoration shown only for sliders, e.g. the [ ] brackets. */
    UPROPERTY(BlueprintReadOnly, Category = "Setting Row", meta = (BindWidgetOptional))
    TObjectPtr<UWidget> SliderFrame;

    virtual void NativeOnInitialized() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;

private:

    UFUNCTION()
    void HandlePrevClicked();

    UFUNCTION()
    void HandleNextClicked();

    UFUNCTION()
    void HandleSliderChanged(float Value);

    void FinishKeyCapture(const FKey& Key);
    void UpdateLook();

    UPROPERTY(Transient)
    TObjectPtr<UWWNSSettingsMenuWidget> Menu;

    int32 Index = INDEX_NONE;
    EWWNSSettingKind Kind = EWWNSSettingKind::Choice;
    bool bSelected = false;
    bool bRowEnabled = true;
    bool bCapturingKey = false;
    bool bRefreshing = false;
};
