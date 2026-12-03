#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNSInteractable.h"
#include "WWNSCarryableComponent.generated.h"

class UWWNSPlacementTargetComponent;

/**
 * Add to a puzzle-critical object to let the player pick it up, carry it and
 * place it on a UWWNSPlacementTargetComponent. Only puzzle-critical objects
 * should carry this (GDD §6.2). Docs/Gameplay/Player-Character-Plan.md §4.4.
 *
 * The object always has a valid resting place: where it started, or the last
 * target it was placed on. Putting it down anywhere else returns it there,
 * so a required object can never be lost.
 *
 * The owner's root must be Movable; BeginPlay makes it so and logs a warning.
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSCarryableComponent : public UActorComponent, public IWWNSInteractable
{
    GENERATED_BODY()

public:

    UWWNSCarryableComponent();

    /** Matched against a placement target's AcceptedItemIDs. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
    FName ItemID;

    /** Verb shown next to the reticle. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
    FText Prompt;

    /** Distance from the eye the object is held at, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ClampMin = "10.0"))
    float HoldDistance = 45.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry")
    bool bCanBePickedUp = true;

    /** Let the interaction trace find the owner's meshes (see MakeActorTraceable). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
    bool bMakeOwnerTraceable = true;

    /** Optional: the target this object starts on. */
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Carry")
    TObjectPtr<AActor> StartingTargetActor;

    UFUNCTION(BlueprintPure, Category = "Carry")
    bool IsCarried() const { return bIsCarried; }

    /** The target the object rests on, or null when it rests where it started. */
    UFUNCTION(BlueprintPure, Category = "Carry")
    UWWNSPlacementTargetComponent* GetRestTarget() const { return RestTarget.Get(); }

    // IWWNSInteractable
    virtual bool CanInteract_Implementation(AActor* InteractingActor) const override;
    virtual void Interact_Implementation(AActor* InteractingActor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;

protected:

    virtual void BeginPlay() override;

private:

    friend class UWWNSCarryComponent;

    FTransform RestTransform;
    TWeakObjectPtr<UWWNSPlacementTargetComponent> RestTarget;
    bool bIsCarried = false;
};
