#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WWNS_PlayerCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UWWNSCarryComponent;
class UWWNSInspectionComponent;
class UWWNSInteractionComponent;
struct FInputActionValue;

/**
 * The player's body in the world. Docs/05-Architecture-Design.md §7 and
 * Docs/Gameplay/Player-Character-Plan.md §3.
 *
 * Deliberately small: a capsule, walking at a deliberate pace, a floating
 * first-person camera, and the components that do the actual work:
 *
 *   Interaction  finds what the player looks at and routes Interact to it
 *   Inspection   the close-up inspection state
 *   Carry        holding and placing puzzle objects
 *
 * It turns input actions into calls on those components and nothing more.
 * Puzzle, clue, memory, pressure and UI logic live elsewhere.
 *
 * Which actions are live is decided by the mapping contexts that
 * AWWNS_PlayerController enables. Assign the input action assets on a
 * Blueprint subclass.
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNS_PlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:

    AWWNS_PlayerCharacter();

    UFUNCTION(BlueprintPure, Category = "Player")
    UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

    UFUNCTION(BlueprintPure, Category = "Player")
    UWWNSInteractionComponent* GetInteractionComponent() const { return Interaction; }

    UFUNCTION(BlueprintPure, Category = "Player")
    UWWNSInspectionComponent* GetInspectionComponent() const { return Inspection; }

    UFUNCTION(BlueprintPure, Category = "Player")
    UWWNSCarryComponent* GetCarryComponent() const { return Carry; }

    // ---- Exploration (IMC_Default) ------------------------------------------

    /** 2D axis: X strafes right, Y walks forward. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> MoveAction;

    /**
     * 2D axis: X turns right, Y looks up. For the mouse, add a Negate (Y)
     * modifier in the mapping context so moving the mouse forward looks up.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> JumpAction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> InteractAction;

    // ---- Inspection (IMC_Inspection) ----------------------------------------

    /** 2D axis: turns the inspected object. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> InspectRotateAction;

    /** 1D axis: positive brings the object closer. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> InspectZoomAction;

    /** Puts the inspected object back. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
    TObjectPtr<UInputAction> InspectExitAction;

    // ---- Body ---------------------------------------------------------------

    /**
     * Show the body mesh while playing, with its head hidden so it does not
     * block the camera. Off by default: the design is a floating camera with
     * no visible body. Turn it on for a placeholder body such as the mannequin.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
    bool bShowBodyInFirstPerson = false;

    /** Bone hidden when the body is shown. "head" on the UE mannequin. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera",
        meta = (EditCondition = "bShowBodyInFirstPerson"))
    FName HeadBoneName = TEXT("head");

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Applies the player's field of view from the game settings. */
    void ApplyUserSettings();

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:

    UPROPERTY(VisibleAnywhere, Category = "Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UWWNSInteractionComponent> Interaction;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UWWNSInspectionComponent> Inspection;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UWWNSCarryComponent> Carry;

    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void Interact();
    void InspectRotate(const FInputActionValue& Value);
    void InspectZoom(const FInputActionValue& Value);
    void InspectExit();
};
