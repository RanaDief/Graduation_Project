#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "WWNSMainMenuWidget.generated.h"

class UButton;
class USaveCoordinationSubsystem;
class UWWNSSettingsMenuWidget;

/**
 * Logic for the start screen. The layout lives in the widget Blueprint
 * (Content/UI/Menus/WBP_MainMenu), which must contain four buttons named
 * NewGameButton, ContinueButton, OptionsButton and QuitButton; restyle or
 * rearrange them freely in the designer.
 *
 * One button is "selected" at a time: hovering a button with the mouse
 * selects it, and so does moving with the keyboard or gamepad. The selected
 * button is drawn with its Hovered brush and SelectedLabelColor, so mouse
 * and keyboard look the same.
 *
 * Continue is enabled when a save exists (CanContinue) and loads it
 * (USaveCoordinationSubsystem::ContinueGame). New Game clears progress
 * held in memory; the old save is overwritten at the first save.
 * Settings (OptionsButton) opens SettingsMenuClass over the key art and
 * hides this menu until it closes. OnOptionsRequested is called as well.
 */
UCLASS(Abstract)
class WORDSWENEVERSAID_API UWWNSMainMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    /** Level that New Game opens. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Main Menu")
    TSoftObjectPtr<UWorld> NewGameLevel;

    /** Seconds the menu takes to fade in from black. 0 shows it at once. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Main Menu", meta = (ClampMin = "0.0"))
    float FadeInTime = 1.5f;

    /** Button text colour. Applied to a TextBlock placed directly in each button. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Main Menu|Style")
    FSlateColor LabelColor = FSlateColor(FLinearColor(0.47f, 0.39f, 0.30f));

    /** Text colour of the selected button. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Main Menu|Style")
    FSlateColor SelectedLabelColor = FSlateColor(FLinearColor(0.86f, 0.70f, 0.50f));

    /** Settings screen opened by the Options button. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Main Menu")
    TSubclassOf<UWWNSSettingsMenuWidget> SettingsMenuClass;

    /** Opens the settings screen and hides this menu until it closes. */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void OpenSettings();

    /** Whether Continue is enabled: by default, whether a save exists. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Main Menu")
    bool CanContinue() const;

    /** Continue was clicked; ContinueGame runs right after. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OnContinueRequested();

    /** Options was clicked. Open the options menu from here. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OnOptionsRequested();

    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void StartNewGame();

    /** Load the save and open its level. Does nothing without a save. */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void ContinueGame();

    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void QuitGame();

    /** Select a button and give it keyboard/gamepad focus. */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void SelectButton(UButton* Button);

    /** Give keyboard/gamepad focus to the first enabled button. */
    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void FocusFirstButton();

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Main Menu", meta = (BindWidget))
    TObjectPtr<UButton> NewGameButton;

    UPROPERTY(BlueprintReadOnly, Category = "Main Menu", meta = (BindWidget))
    TObjectPtr<UButton> ContinueButton;

    UPROPERTY(BlueprintReadOnly, Category = "Main Menu", meta = (BindWidget))
    TObjectPtr<UButton> OptionsButton;

    UPROPERTY(BlueprintReadOnly, Category = "Main Menu", meta = (BindWidget))
    TObjectPtr<UButton> QuitButton;

    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

    UFUNCTION()
    void HandleNewGameHovered();

    UFUNCTION()
    void HandleContinueHovered();

    UFUNCTION()
    void HandleOptionsHovered();

    UFUNCTION()
    void HandleQuitHovered();

    UFUNCTION()
    void HandleNewGameClicked();

    UFUNCTION()
    void HandleContinueClicked();

    UFUNCTION()
    void HandleOptionsClicked();

    UFUNCTION()
    void HandleQuitClicked();

    UFUNCTION()
    void HandleSettingsClosed();

    UFUNCTION()
    void HandleContinueLoaded(bool bSuccess);

    TArray<UButton*, TInlineAllocator<4>> GetButtons() const;

    /** Keep the highlight on the focused button; win focus back if it strayed. */
    void UpdateSelection();
    void ApplySelectedLook(UButton* Selected);

    /** Each button's designer style, before the selected look is applied. */
    TMap<TObjectPtr<UButton>, FButtonStyle> BaseStyles;

    UPROPERTY(Transient)
    TObjectPtr<UButton> SelectedButton;

    UPROPERTY(Transient)
    TObjectPtr<UWWNSSettingsMenuWidget> SettingsMenu;

    float FadeElapsed = 0.0f;
    bool bLeaving = false;

    USaveCoordinationSubsystem* GetSaves() const;

    /** Stop taking input and hand the cursor back before a level opens. */
    void LeaveMenu();
};
