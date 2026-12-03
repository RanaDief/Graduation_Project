#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WWNS_PlayerCharacter.generated.h"

class UCameraComponent;
class UInputAction;
struct FInputActionValue;

/**
 * The player's body in the world, as described in
 * Docs/05-Architecture-Design.md §7.
 *
 * It is deliberately small: a capsule, character movement, and a floating
 * first-person camera at eye height with no visible body mesh. It turns the
 * Move, Look and Jump actions into movement. Interaction, inspection, puzzle,
 * memory and pressure behaviour belong in components or other systems, not
 * here.
 *
 * Which actions are active at a given moment is decided by the mapping
 * contexts that AWWNS_PlayerController enables. Assign the input action
 * assets on a Blueprint subclass.
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNS_PlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:

    AWWNS_PlayerCharacter();

    UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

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

    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    /**
     * Called when the player presses Interact. Empty for now: the interaction
     * component will handle this once it exists.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "Input")
    void OnInteractPressed();

private:

    UPROPERTY(VisibleAnywhere, Category = "Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void Interact();
};
