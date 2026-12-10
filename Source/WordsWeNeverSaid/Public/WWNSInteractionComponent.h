#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNSInteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnInteractionFocusChanged,
    AActor*, NewTarget,
    AActor*, OldTarget);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnInteracted,
    AActor*, Target);

/**
 * Finds what the player is looking at and routes Interact to it.
 * Docs/Gameplay/Player-Character-Plan.md §4.1.
 *
 * One pipeline for every interaction: a camera trace on the Interactable
 * channel, an interaction range, and a line-of-sight check. It traces on a
 * timer (TraceRate per second) and only in Exploration mode, so nothing is
 * focused while the player inspects an object or works a puzzle.
 *
 * The target is an actor that implements IWWNSInteractable, or an actor with
 * a component that does. What using it means is up to the target.
 *
 * While the player carries an object, focus and Interact go to the carry
 * component instead (aiming at placement targets).
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSInteractionComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UWWNSInteractionComponent();

    /** Maximum distance from the camera to an interactable, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "10.0"))
    float InteractionRange = 200.0f;

    /** Focus updates per second. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "1.0", ClampMax = "60.0"))
    float TraceRate = 15.0f;

    /** Highlight the focused object through custom depth, for an outline post-process. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bHighlightFocused = true;

    /** Fires when the focused object changes (either may be null). For the reticle and prompt. */
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteractionFocusChanged OnFocusChanged;

    /** Fires after Interact was sent to a target. */
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteracted OnInteracted;

    /** Use the focused object, or place/put back the carried one. Bound to IA_Interact. */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void Interact();

    UFUNCTION(BlueprintPure, Category = "Interaction")
    AActor* GetFocusedActor() const { return FocusedActor.Get(); }

    /** The prompt for the current focus, or empty when nothing is focused. */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    FText GetFocusedPrompt() const;

    /** Recheck focus now instead of waiting for the next timer tick. */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void RefreshFocus();

    /** Drop the current focus, e.g. before changing mode. */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void ClearFocus();

    /** The player's eye position and view direction. */
    bool GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

    /**
     * Trace from the eye along the view on Channel, up to Range, ignoring the
     * player and anything in IgnoredActors. Shared with the carry component.
     */
    bool TraceFromView(ECollisionChannel Channel, float Range, FHitResult& OutHit,
        const TArray<const AActor*>& IgnoredActors = {}) const;

    /** The object on Actor that implements IWWNSInteractable: the actor or one of its components. */
    static UObject* FindInteractable(AActor* Actor);

    /**
     * Make Actor's visible meshes block the Interactable channel so the trace
     * can find it. Meshes without collision get query-only collision that
     * ignores every other channel, so the player still walks as before.
     */
    static void MakeActorTraceable(AActor* Actor);

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    void UpdateFocus();
    void SetFocus(AActor* NewActor, UObject* NewInteractable);
    bool CanTrace() const;
    bool HasLineOfSight(const FVector& From, const FHitResult& Hit) const;
    void SetHighlighted(AActor* Actor, bool bHighlighted) const;

    TWeakObjectPtr<AActor> FocusedActor;
    TWeakObjectPtr<UObject> FocusedInteractable;
    FTimerHandle TraceTimer;
};
