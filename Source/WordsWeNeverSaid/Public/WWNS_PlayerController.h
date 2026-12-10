#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WWNS_PlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UWWNSPauseMenuWidget;
class SWidget;

/** What the player is currently doing; decides which controls are live. */
UENUM(BlueprintType)
enum class EWWNSControlMode : uint8
{
    /** Walking and looking around. Uses the default mapping context. */
    Exploration,

    /** Holding an object up close; the mouse rotates it instead of the camera. */
    Inspection,

    /** Working a puzzle such as sentence reconstruction, with the cursor shown. */
    Puzzle
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnControlModeChanged,
    EWWNSControlMode,
    NewMode,
    EWWNSControlMode,
    PreviousMode
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPauseMenuChanged, bool, bOpen);

/**
 * The player's controller, as described in Docs/05-Architecture-Design.md §6.
 *
 * It owns which Enhanced Input mapping contexts are active and how the mouse
 * behaves. Exploration uses DefaultMappingContext. Inspection and Puzzle swap
 * it out for their own context, so walking and camera look stop while the
 * player handles an object or a puzzle, and come back when they leave it.
 *
 * Systems change mode through SetControlMode and listen to
 * OnControlModeChanged. Puzzle rules do not belong here.
 *
 * Assign the mapping context assets on a Blueprint subclass.
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNS_PlayerController : public APlayerController
{
    GENERATED_BODY()

public:

    /** Exploration controls: move, look, jump, interact. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> DefaultMappingContext;

    /** Inspection controls: rotate, zoom, put down. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> InspectionMappingContext;

    /** Puzzle controls, used together with the mouse cursor. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> PuzzleMappingContext;

    /** Priority for DefaultMappingContext. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    int32 DefaultContextPriority = 0;

    /** Priority for the Inspection and Puzzle contexts. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    int32 ModeContextPriority = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputMappingContext> SystemMappingContext;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> PauseAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    int32 SystemContextPriority = 10;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pause")
    TSubclassOf<UWWNSPauseMenuWidget> PauseMenuClass;

    UPROPERTY(BlueprintAssignable, Category = "Pause")
    FOnPauseMenuChanged OnPauseMenuChanged;

    UFUNCTION(BlueprintCallable, Category = "Pause")
    bool OpenPauseMenu();

    UFUNCTION(BlueprintCallable, Category = "Pause")
    void ClosePauseMenu();

    UFUNCTION(BlueprintCallable, Category = "Pause")
    void TogglePauseMenu();

    UFUNCTION(BlueprintPure, Category = "Pause")
    bool IsPauseMenuOpen() const { return bPauseMenuOpen; }

    UFUNCTION(BlueprintPure, Category = "Pause")
    bool CanOpenPauseMenu() const;

    UFUNCTION(BlueprintPure, Category = "Pause")
    UWWNSPauseMenuWidget* GetPauseMenu() const { return PauseMenu; }

    /** Fires after the mode changes and its controls are in place. */
    UPROPERTY(BlueprintAssignable, Category = "Input")
    FOnControlModeChanged OnControlModeChanged;

    /** Switch controls, input mode and cursor to the given mode. */
    UFUNCTION(BlueprintCallable, Category = "Input")
    void SetControlMode(EWWNSControlMode NewMode);

    UFUNCTION(BlueprintPure, Category = "Input")
    EWWNSControlMode GetControlMode() const { return ControlMode; }

    /**
     * Console command for testing mode switches before inspection and
     * puzzles exist, e.g. "WWNSControlMode Puzzle".
     */
    UFUNCTION(Exec)
    void WWNSControlMode(const FString& ModeName);

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupInputComponent() override;

private:

    /** The mapping context that belongs to a mode. */
    UInputMappingContext* GetModeContext(EWWNSControlMode Mode) const;

    /** Remove the contexts of PreviousMode and add those of ControlMode. */
    void ApplyMappingContexts(EWWNSControlMode PreviousMode);

    /** Set input mode and cursor visibility for ControlMode. */
    void ApplyInputMode();

    EWWNSControlMode ControlMode = EWWNSControlMode::Exploration;

    UFUNCTION()
    void HandlePauseMenuResume();

    void RestoreInputAfterPause();

    UPROPERTY(Transient)
    TObjectPtr<UWWNSPauseMenuWidget> PauseMenu;

    TWeakPtr<SWidget> FocusBeforePause;
    bool bPauseMenuOpen = false;
    bool bPauseHidHUD = false;
    bool bIgnoreInputBeforePause = false;
    bool bCursorBeforePause = false;
    bool bHideCursorDuringCaptureBeforePause = true;
    EMouseCaptureMode CaptureModeBeforePause = EMouseCaptureMode::CapturePermanently;
    EMouseLockMode LockModeBeforePause = EMouseLockMode::DoNotLock;
};
