#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WWNSMainMenuWidget.generated.h"

class UButton;

/**
 * Logic for the start screen. The layout lives in the widget Blueprint
 * (Content/UI/Menus/WBP_MainMenu), which must contain four buttons named
 * NewGameButton, ContinueButton, OptionsButton and QuitButton; restyle or
 * rearrange them freely in the designer.
 *
 * Continue stays disabled until a save system exists (CanContinue).
 * Options calls OnOptionsRequested, for the options menu to hook into.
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

    /** Whether Continue is enabled. False until saving exists. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Main Menu")
    bool CanContinue() const;

    /** Continue was clicked. No default behaviour yet. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OnContinueRequested();

    /** Options was clicked. Open the options menu from here. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Main Menu")
    void OnOptionsRequested();

    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void StartNewGame();

    UFUNCTION(BlueprintCallable, Category = "Main Menu")
    void QuitGame();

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
    void HandleNewGameClicked();

    UFUNCTION()
    void HandleContinueClicked();

    UFUNCTION()
    void HandleOptionsClicked();

    UFUNCTION()
    void HandleQuitClicked();

    float FadeElapsed = 0.0f;
    bool bLeaving = false;
};
