#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "WWNSInteractable.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UWWNSInteractable : public UInterface
{
    GENERATED_BODY()
};

/**
 * Anything the player can use: implemented by an actor, or by one of its
 * components (UWWNSInspectableComponent, UWWNSCarryableComponent).
 *
 * UWWNSInteractionComponent finds the object the player is looking at and
 * calls these. The object decides what using it means; the player character
 * never needs to know its class. Implementable in C++ and in Blueprint.
 *
 * Implement at least CanInteract and Interact. The engine's default
 * CanInteract returns false, so an object that does not implement it is never
 * focused. An empty prompt is shown as "Interact".
 *
 * See Docs/Gameplay/Player-Character-Plan.md §4.2.
 */
class WORDSWENEVERSAID_API IWWNSInteractable
{
    GENERATED_BODY()

public:

    /** Whether the player can use this right now. Unusable objects are not focused. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool CanInteract(AActor* InteractingActor) const;

    /** The player started looking at this within range. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void OnFocused(AActor* InteractingActor);

    /** The player stopped looking at this, moved away, or changed mode. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void OnUnfocused(AActor* InteractingActor);

    /** The player pressed Interact while looking at this. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void Interact(AActor* InteractingActor);

    /** Short verb shown next to the reticle, e.g. "Inspect" or "Pick up". */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    FText GetInteractionPrompt() const;
};
