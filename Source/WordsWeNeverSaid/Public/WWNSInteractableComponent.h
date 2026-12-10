#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNSInteractable.h"
#include "WWNSInteractableComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnInteractableEvent,
    AActor*, InteractingActor);

/**
 * General-purpose interactable: add it to any actor to make it usable with E,
 * then handle "On Interacted" in that actor's Blueprint (or bind to it from
 * another actor). For one-off interactions such as a light switch, a drawer
 * or a door, without writing a class or implementing the interface by hand.
 * Docs/Gameplay/Player-Character-Plan.md §4.2.
 *
 * It only reports the interaction; what happens is up to the listener. For
 * inspecting or carrying, use UWWNSInspectableComponent or
 * UWWNSCarryableComponent instead.
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSInteractableComponent : public UActorComponent, public IWWNSInteractable
{
    GENERATED_BODY()

public:

    UWWNSInteractableComponent();

    /** Verb shown next to the reticle, e.g. "Open" or "Switch on". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    FText Prompt;

    /** Whether the player can use it right now. Disabled objects are not focused. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bEnabled = true;

    /** Disable itself after the first use. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bSingleUse = false;

    /** Let the interaction trace find the owner's meshes (see MakeActorTraceable). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
    bool bMakeOwnerTraceable = true;

    /** The player pressed Interact while looking at this. */
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteractableEvent OnInteracted;

    /** The player started looking at this within range. */
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteractableEvent OnFocusGained;

    /** The player stopped looking at this, moved away, or changed mode. */
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteractableEvent OnFocusLost;

    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void SetEnabled(bool bNewEnabled) { bEnabled = bNewEnabled; }

    /** Times it has been used since BeginPlay. */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    int32 GetUseCount() const { return UseCount; }

    // IWWNSInteractable
    virtual bool CanInteract_Implementation(AActor* InteractingActor) const override;
    virtual void OnFocused_Implementation(AActor* InteractingActor) override;
    virtual void OnUnfocused_Implementation(AActor* InteractingActor) override;
    virtual void Interact_Implementation(AActor* InteractingActor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;

protected:

    virtual void BeginPlay() override;

private:

    int32 UseCount = 0;
};
