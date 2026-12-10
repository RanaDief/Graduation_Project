
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWNSInteractable.h"
#include "MemoryEchoTrigger.generated.h"

class USphereComponent;
class UTexture2D;
class SEchoIris;
class UMemoryEchoDataAsset;
class AMemoryEchoScene;
class AStaticMeshActor;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundBase;
class AMemoryEchoTrigger;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMemoryEchoFinished, AMemoryEchoTrigger*, Trigger);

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

    /**
     * Optional. A memory to live through as a small scene, for example the
     * father-and-son memory behind the family photo. When set, the darkness
     * closes, opens again on the scene, closes over the scene's last
     * EndLeadSeconds and opens back on the player. The memory screen
     * (PresentationComponentClass) is not shown, since the scene replaces it.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo")
    TObjectPtr<AMemoryEchoScene> MemoryScene;

    // ---- Reaction -----------------------------------------------------------
    // What happens in the room the moment the player interacts: the object
    // falls and breaks, and a symbol elsewhere lights up and stays lit.

    /** Optional. Tips off the wall, falls to the floor and shatters on interaction. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction")
    TObjectPtr<AActor> FallingObject;

    /** Played where FallingObject shatters. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction")
    TObjectPtr<USoundBase> ShatterSound;

    /** Number of pieces FallingObject breaks into. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction", meta = (ClampMin = "0", ClampMax = "40"))
    int32 ShatterPieces = 14;

    /**
     * Optional. Lights up on interaction and stays lit, e.g. the square symbol on
     * the hospital door. Its first material needs Color and Intensity
     * parameters (M_MemoryGlow does).
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction")
    TObjectPtr<AStaticMeshActor> SymbolToLight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction")
    FLinearColor SymbolColor = FLinearColor(0.08f, 0.42f, 1.0f, 1.0f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction", meta = (ClampMin = "0.0"))
    float SymbolIntensity = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Echo|Reaction", meta = (ClampMin = "0.05"))
    float SymbolFadeSeconds = 1.5f;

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

    /** Fires once the memory is over and the view has started opening on the player again. */
    UPROPERTY(BlueprintAssignable, Category = "Memory Echo")
    FOnMemoryEchoFinished OnEchoFinished;

    /** True once this trigger's memory has played. */
    UFUNCTION(BlueprintPure, Category = "Memory Echo")
    bool HasPlayed() const { return bHasPlayed; }

    /** True while the lead-in, the memory or its scene is on screen. */
    UFUNCTION(BlueprintPure, Category = "Memory Echo")
    bool IsEchoBusy() const { return bPlayPending || bEchoPlaying || bScenePlaying; }

protected:

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;


private:

    /** Starts closing the view; it is fully shut after InCloseSeconds. */
    void BeginEchoVisuals(float InCloseSeconds);
    void EnsureIris();
    void RedrawIris();
    void FinishPendingPlay();
    void EnsurePresentation();
    void TearDownPresentation();
    /** Fades out the memory's audio and removes its VFX and subtitle. */
    void StopEchoPresentation();
    void UpdateTickEnabled();

    /** Plays MemoryScene and opens the view on it. */
    void StartScene();
    /** Called by MemoryScene near its end: close the view over the last moments. */
    UFUNCTION()
    void HandleSceneEnding();
    /** The view is shut: hand the camera back and open the view on the player. */
    void FinishScene();

    void StartReaction();
    void StepReaction();
    void Shatter(const FVector& Where);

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
    FTimerHandle SceneExitTimer;
    FTimerHandle ReactionTimer;
    bool bReactionStarted = false;

    /** Movable stand-in for FallingObject while it falls. */
    UPROPERTY(Transient)
    TObjectPtr<AStaticMeshActor> FallingCopy;
    FVector FallStart = FVector::ZeroVector;
    FVector FallAway = FVector::ZeroVector;    // horizontal, off the wall
    FRotator FallStartRotation = FRotator::ZeroRotator;
    float FallFloorZ = 0.0f;
    float ReactionElapsed = 0.0f;
    bool bFalling = false;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> SymbolMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> SymbolLight;
    float CloseSeconds = 4.5f;   // how long the current close takes
    bool bScenePlaying = false;  // MemoryScene is on screen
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
