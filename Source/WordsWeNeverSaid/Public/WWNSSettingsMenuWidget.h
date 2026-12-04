#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WWNSSettingRowWidget.h"
#include "WWNSSettingsMenuWidget.generated.h"

class UButton;
class UPanelWidget;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UWWNSSettingsTabWidget;
class UWWNSGameUserSettings;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWWNSSettingsMenuClosed);

/** One entry in the settings list. Built in code; see BuildSettings(). */
struct FWWNSSettingDef
{
    FName Id;
    int32 Tab = 0;
    FText Label;
    FText Description;
    EWWNSSettingKind Kind = EWWNSSettingKind::Choice;

    /** Choice: option labels; the value is the option index. */
    TArray<FText> Options;

    /** Slider: range and step of the value; Format turns it into text. */
    float Min = 0.0f;
    float Max = 1.0f;
    float Step = 0.05f;
    TFunction<FText(float)> Format;

    TFunction<float()> Get;
    TFunction<void(float)> Set;
    float Default = 0.0f;
    TFunction<bool()> IsEnabled;

    /** Key: index into UWWNSSettingsConfig::KeyBindings. */
    int32 KeyIndex = INDEX_NONE;
};

/**
 * The settings screen: a tab column (General, Graphics, Audio, Controls,
 * Accessibility), the selected tab's settings, and Restore Defaults /
 * Apply Changes / Back. Layout in WBP_SettingsMenu; rows and tabs are
 * created from RowClass / TabClass. Docs/UI/Settings-Screen.md.
 *
 * Changes are pending until Apply Changes. Leaving with pending changes asks
 * whether to apply or discard them (ConfirmPanel). Restore Defaults resets
 * the current tab only, also pending.
 *
 * Keyboard/gamepad: up/down select, left/right change, Q/E or the shoulder
 * buttons switch tabs, Escape or B goes back.
 */
UCLASS(Abstract)
class WORDSWENEVERSAID_API UWWNSSettingsMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settings Menu")
    TSubclassOf<UWWNSSettingRowWidget> RowClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settings Menu")
    TSubclassOf<UWWNSSettingsTabWidget> TabClass;

    /** Icons for General, Graphics, Audio, Controls, Accessibility. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settings Menu")
    TArray<TObjectPtr<UTexture2D>> TabIcons;

    /** Fired when the player leaves the menu. The owner removes it. */
    UPROPERTY(BlueprintAssignable, Category = "Settings Menu")
    FOnWWNSSettingsMenuClosed OnClosed;

    UFUNCTION(BlueprintCallable, Category = "Settings Menu")
    void SelectTab(int32 TabIndex);

    UFUNCTION(BlueprintCallable, Category = "Settings Menu")
    void ApplyChanges();

    UFUNCTION(BlueprintCallable, Category = "Settings Menu")
    void RestoreDefaults();

    /** Leaves, asking first if there are pending changes. */
    UFUNCTION(BlueprintCallable, Category = "Settings Menu")
    void RequestBack();

    UFUNCTION(BlueprintPure, Category = "Settings Menu")
    bool HasPendingChanges() const;

    // Called by rows and tabs.
    void SelectRow(int32 RowIndex);
    void StepValue(int32 RowIndex, int32 Direction);
    void SetSliderValue(int32 RowIndex, float Value);
    void SetCapturedKey(int32 RowIndex, const FKey& Key);

    /** For tests: number of settings and their ids. */
    TArray<FName> GetSettingIds() const;
    float GetSettingValue(FName Id) const;
    void SetSettingValue(FName Id, float Value);
    int32 GetCurrentTab() const { return CurrentTab; }
    int32 GetRowCount() const { return Rows.Num(); }

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidget))
    TObjectPtr<UPanelWidget> TabList;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidget))
    TObjectPtr<UPanelWidget> RowList;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidget))
    TObjectPtr<UButton> RestoreDefaultsButton;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidget))
    TObjectPtr<UButton> ApplyButton;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidget))
    TObjectPtr<UButton> BackButton;

    /** Optional: scrolls the selected row into view. */
    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UScrollBox> RowScroll;

    /** Optional: describes the selected setting. */
    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> DescriptionText;

    /** Optional: shows the project version. */
    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> VersionText;

    /** Optional: "apply your changes?" prompt with three buttons. */
    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UWidget> ConfirmPanel;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UButton> ConfirmApplyButton;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UButton> ConfirmDiscardButton;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Menu", meta = (BindWidgetOptional))
    TObjectPtr<UButton> ConfirmCancelButton;

    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:

    void BuildSettings();
    void BuildTabs();
    void RebuildRows();
    void RefreshRows();
    void RefreshButtons();
    void Close();
    void DiscardChanges();
    void SnapshotValues();
    void ShowConfirm(bool bShow);
    float ReadValue(int32 SettingIndex) const;
    void WriteValue(int32 SettingIndex, float Value);
    FText FormatValue(int32 SettingIndex) const;
    bool IsSettingEnabled(int32 SettingIndex) const;
    const ULocalPlayer* GetPlayer() const;

    UFUNCTION() void HandleApplyClicked();
    UFUNCTION() void HandleRestoreClicked();
    UFUNCTION() void HandleBackClicked();
    UFUNCTION() void HandleConfirmApply();
    UFUNCTION() void HandleConfirmDiscard();
    UFUNCTION() void HandleConfirmCancel();

    TArray<FWWNSSettingDef> Settings;
    TArray<float> OriginalValues;

    /** Key rows: the pending key per KeyBindings entry. */
    TArray<FKey> PendingKeys;
    TArray<FKey> AppliedKeys;

    /** Resolutions offered in General. */
    TArray<FIntPoint> Resolutions;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UWWNSSettingsTabWidget>> Tabs;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UWWNSSettingRowWidget>> Rows;

    /** Setting index for each row in Rows. */
    TArray<int32> RowSettings;

    int32 CurrentTab = 0;
    int32 SelectedRow = 0;
    bool bConfirmOpen = false;
};
