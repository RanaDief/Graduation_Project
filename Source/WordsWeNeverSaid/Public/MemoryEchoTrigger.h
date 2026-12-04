
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWNSInteractable.h"
#include "MemoryEchoTrigger.generated.h"

class USphereComponent;
class UTexture2D;
class SEchoIris;
class UMemoryEchoDataAsset;

/**
 * Place this on an object that should play a Memory Echo when the player
 * interacts with it, for example the family photograph in Level 1.
 *
 * Matches the trigger flow in Docs/Gameplay/Memory-Echoes.md:
 *     Interact -> Echo Plays -> Visual Appears -> Echo Ends
 *
 * It only asks the Memory Echo subsystem to activate a memory. Presentation
 * stays with BP_MemoryEchoPresentationComponent, which already listens for
 * OnMemoryActivated, so this adds no second copy of that logic.
 *
 * The player uses it through the shared interaction pipeline: it implements
 * IWWNSInteractable, and its sphere blocks the Interactable trace channel, so
 * UWWNSInteractionComponent focuses it like any other object (range and
 * line of sight included). It is no longer focusable once its memory played.
 */
UCLASS()
class WORDSWENEVERSAID_API AMemoryEchoTrigger : public AActor, public IWWNSInteractable
{
    GENERATED_BODY()

public:

    AMemoryEchoTrigger();

    /** The memory to activate. Leave empty and the trigger does nothing. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo")
    TObjectPtr<UMemoryEchoDataAsset> Memory;

    /**
     * Radius of the area the player aims at to use the trigger, in cm. Keep it
     * about the size of the object it sits on; how close the player must be is
     * the interaction component's range.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo",
        meta = (ClampMin = "5.0", UIMin = "5.0"))
    float AimRadius = 30.0f;

    /** Verb shown next to the reticle. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo")
    FText PromptText = NSLOCTEXT("WWNSInteraction", "EchoPrompt", "Remember");

    /**
     * Optional. Set this to BP_MemoryEchoPresentationComponent and the trigger
     * creates one at the moment the echo plays and removes it when the player
     * closes it, so a level needs nothing else wired up and the screen stays
     * clear until then. Leave it empty when the player or game mode owns one.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo")
    TSubclassOf<UActorComponent> PresentationComponentClass;

    // ---- Echo visuals -------------------------------------------------------
    // Nothing happens to the room until the player interacts. On interaction
    // darkness creeps in from the edges of the screen toward the centre in
    // uneven, drifting fingers, slowly at first and then swallowing the middle.
    // It draws back the same way when the echo is dismissed.

    /** Turn the iris transition on or off for this trigger. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals")
    bool bEnableEchoVisuals = true;

    /** Colour the view closes to. Black leads straight into the memory screen. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals")
    FLinearColor EchoFadeColor = FLinearColor::Black;

    /** How ragged the advancing edge is. 0 is a clean circle, 1 is very torn. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float EdgeRoughness = 0.75f;

    /** Width of the soft falloff at the edge of the darkness. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals", meta = (ClampMin = "0.02", ClampMax = "0.6"))
    float EdgeSoftness = 0.16f;

    /** Seconds for the view to open back up after the echo is dismissed. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals", meta = (ClampMin = "0.05"))
    float EchoFadeSeconds = 3.0f;

    /**
     * Safety limit, in seconds, on how long the view stays closed. It normally
     * opens when the presentation closes; this covers the case where nothing
     * reports that. 0 means no limit.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals", meta = (ClampMin = "0.0"))
    float MaxEchoVisualSeconds = 30.0f;

    /** Open the view early, e.g. from a custom presentation. */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo|Visuals")
    void EndEchoVisuals();

    /**
     * Seconds the view takes to close in, and so the gap between interacting
     * and the memory screen appearing. 0 shows the screen at once.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Visuals", meta = (ClampMin = "0.0"))
    float PresentationDelaySeconds = 4.5f;

    /**
     * What interacting does: starts the echo visuals, then plays the memory
     * after PresentationDelaySeconds. Use PlayMemory to skip the lead-in.
     * (Named Interact before the interaction interface existed; a core
     * redirect keeps old Blueprint calls working.)
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    void BeginEcho();

    // IWWNSInteractable
    virtual bool CanInteract_Implementation(AActor* InteractingActor) const override;
    virtual void Interact_Implementation(AActor* InteractingActor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;

    /**
     * Close the echo: removes the presentation this trigger created, stops the
     * memory's audio, VFX and subtitle, and ends the look.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    void DismissEcho();

    /**
     * Activate the memory. Safe to call from Blueprint or from the real
     * interaction system later.
     * @return true if the subsystem accepted it; false if it was invalid or
     *         had already played.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    bool PlayMemory();

protected:

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


private:

    void BeginEchoVisuals();
    void EnsureIris();
    void RedrawIris();
    void FinishPendingPlay();
    void EnsurePresentation();
    void TearDownPresentation();
    /** Fades out the memory's audio and removes its VFX and subtitle. */
    void StopEchoPresentation();
    void UpdateTickEnabled();

    /** Bound to the presentation component's OnMemoryPresentationClosed, when it has one. */
    UFUNCTION()
    void HandlePresentationClosed();

    /** The darkness mask, redrawn each frame while it moves; no asset needed. */
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> IrisTexture;

    /** The full-screen widget that draws the mask. */
    TSharedPtr<SEchoIris> IrisWidget;

    /** Presentation component created by this trigger, if any. */
    UPROPERTY(Transient)
    TObjectPtr<UActorComponent> SpawnedPresentation;

    FTimerHandle PendingPlayTimer;
    bool bPlayPending = false;   // visuals started, memory screen not shown yet
    bool bEchoPlaying = false;   // view is closed or closing
    bool bHasPlayed = false;     // the memory is spent
    float IrisClosed = 0.0f;     // 0 = view fully open, 1 = fully closed
    float EchoElapsed = 0.0f;

    /** What the interaction trace hits. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Memory Echo",
        meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USphereComponent> InteractionSphere;
};
