#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InputCoreTypes.h"
#include "Styling/SlateTypes.h"
#include "WWNSPauseMenuWidget.generated.h"

class UButton;
class UWWNSSettingsMenuWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWWNSPauseMenuResume);

UCLASS(Abstract)
class WORDSWENEVERSAID_API UWWNSPauseMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    static constexpr int32 ViewportZOrder = 1000;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause Menu")
    TSubclassOf<UWWNSSettingsMenuWidget> SettingsMenuClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause Menu")
    TSoftObjectPtr<UWorld> MainMenuLevel;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause Menu", meta = (ClampMin = "0.0"))
    float FadeInTime = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause Menu|Style")
    FSlateColor LabelColor = FSlateColor(FLinearColor(0.40f, 0.33f, 0.25f));

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause Menu|Style")
    FSlateColor SelectedLabelColor = FSlateColor(FLinearColor(0.86f, 0.70f, 0.50f));

    UPROPERTY(BlueprintAssignable, Category = "Pause Menu")
    FOnWWNSPauseMenuResume OnResumeRequested;

    void SetCloseKeys(const TArray<FKey>& Keys);

    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void RequestResume();

    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void OpenSettings();

    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void ShowLeavePrompt(bool bShow);

    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void ReturnToMainMenu();

    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void QuitGame();

    UFUNCTION(BlueprintCallable, Category = "Pause Menu")
    void SelectButton(UButton* Button);

    UFUNCTION(BlueprintPure, Category = "Pause Menu")
    bool IsLeavePromptOpen() const { return bPromptOpen; }

    UFUNCTION(BlueprintPure, Category = "Pause Menu")
    bool IsSettingsOpen() const { return SettingsMenu != nullptr; }

    UFUNCTION(BlueprintPure, Category = "Pause Menu")
    UButton* GetSelectedButton() const { return SelectedButton; }

    UFUNCTION(BlueprintPure, Category = "Pause Menu")
    UWWNSSettingsMenuWidget* GetSettingsMenu() const { return SettingsMenu; }

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UButton> ResumeButton;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UButton> SettingsButton;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UButton> QuitButton;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UWidget> LeavePrompt;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidgetOptional))
    TObjectPtr<UWidget> MenuColumn;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UButton> LeaveMainMenuButton;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UButton> LeaveQuitButton;

    UPROPERTY(BlueprintReadOnly, Category = "Pause Menu", meta = (BindWidget))
    TObjectPtr<UButton> LeaveCancelButton;

    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:

    UFUNCTION()
    void HandleResumeClicked();

    UFUNCTION()
    void HandleSettingsClicked();

    UFUNCTION()
    void HandleQuitClicked();

    UFUNCTION()
    void HandleLeaveMainMenuClicked();

    UFUNCTION()
    void HandleLeaveQuitClicked();

    UFUNCTION()
    void HandleLeaveCancelClicked();

    UFUNCTION()
    void HandleSettingsClosed();

    using FButtonRow = TArray<UButton*, TInlineAllocator<3>>;

    FButtonRow GetMenuButtons() const;
    FButtonRow GetPromptButtons() const;
    FButtonRow GetActiveButtons() const;

    static void LinkRow(const FButtonRow& Row, bool bVertical);

    bool IsBackKey(const FKey& Key) const;
    void HandleBack();
    void UpdateSelection();
    void ApplySelectedLook();

    TMap<TObjectPtr<UButton>, FButtonStyle> BaseStyles;
    TArray<FKey> CloseKeys;
    FKey ArmedBackKey;

    UPROPERTY(Transient)
    TObjectPtr<UButton> SelectedButton;

    UPROPERTY(Transient)
    TObjectPtr<UWWNSSettingsMenuWidget> SettingsMenu;

    TWeakObjectPtr<UButton> LastHovered;
    float FadeElapsed = 0.0f;
    bool bPromptOpen = false;
    bool bLeaving = false;
};
