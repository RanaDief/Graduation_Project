#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNSInteractable.h"
#include "WWNSInspectableComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnInspectableInspected,
    AActor*, InspectedActor,
    FName, ClueID);

/**
 * Add to any actor in a level to make it inspectable: the player can pick it
 * up into the inspection view, turn it over, read its description and put it
 * back. No Blueprint needed. Docs/Gameplay/Player-Character-Plan.md §4.3.
 *
 * OnInspected fires once, the first time the player finishes inspecting it.
 * That is what counts as "explicitly inspected" for clues: looking at,
 * focusing or approaching the object does not.
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSInspectableComponent : public UActorComponent, public IWWNSInteractable
{
    GENERATED_BODY()

public:

    UWWNSInspectableComponent();

    /** Identifies this object to puzzle systems, e.g. "FamilyPhoto". Optional. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspection")
    FName ClueID;

    /** Name shown while inspecting. Optional. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspection")
    FText DisplayName;

    /** Short text shown while inspecting. Optional. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspection", meta = (MultiLine = "true"))
    FText Description;

    /** Verb shown next to the reticle. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspection")
    FText Prompt;

    /**
     * Distance from the eye the object is held at, in cm. Larger objects are
     * pushed back automatically so they fit the view.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspection", meta = (ClampMin = "10.0"))
    float InspectDistance = 40.0f;

    /** Let the interaction trace find the owner's meshes (see MakeActorTraceable). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inspection")
    bool bMakeOwnerTraceable = true;

    /** Turn inspection off, e.g. until a puzzle step unlocks it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection")
    bool bCanBeInspected = true;

    /** First time the player finishes inspecting this object. */
    UPROPERTY(BlueprintAssignable, Category = "Inspection")
    FOnInspectableInspected OnInspected;

    UFUNCTION(BlueprintPure, Category = "Inspection")
    bool HasBeenInspected() const { return bHasBeenInspected; }

    /** Called by the inspection component when an inspection of this object ends. */
    void NotifyInspectionFinished();

    // IWWNSInteractable
    virtual bool CanInteract_Implementation(AActor* InteractingActor) const override;
    virtual void Interact_Implementation(AActor* InteractingActor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;

protected:

    virtual void BeginPlay() override;

private:

    bool bHasBeenInspected = false;
};
