
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MemoryEchoSubsystem.generated.h"

class AActor;
class UAudioComponent;
class UMemoryEchoDataAsset;
class UNiagaraComponent;
struct FStreamableHandle;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnMemoryActivated,
    UMemoryEchoDataAsset*,
    ActivatedMemory
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMemoryPressureChange,
    UMemoryEchoDataAsset*, Memory,
    float, PressureDelta
);

/**
 * Owns the Memory Echo rules and plays a memory's presentation.
 *
 *   Trigger (or Blueprint) -> ActivateMemory -> OnMemoryActivated   (UI: BP_MemoryEchoPresentationComponent)
 *                                            -> OnMemoryPressureChange (UWWNSEmotionalPressureSubsystem)
 *                                            -> EchoAudio, EchoVFX (played here), SubtitleText (UWWNSSubtitleSubsystem)
 *
 * Audio and VFX are soft references on the data asset; they are loaded in the
 * background by PreloadPresentation (the trigger calls it as the echo begins)
 * or, at the latest, on activation. Docs/Gameplay/Memory-Echoes.md.
 */
UCLASS()
class WORDSWENEVERSAID_API UMemoryEchoSubsystem
    : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    virtual void Deinitialize() override;

    /** The memory's UI listens to this. */
    UPROPERTY(BlueprintAssignable, Category = "Memory Echo")
    FOnMemoryActivated OnMemoryActivated;

    /**
     * Broadcast when a memory with a non-zero PressureDelta activates. The
     * emotional pressure system binds to this and applies the change.
     */
    UPROPERTY(BlueprintAssignable, Category = "Memory Echo")
    FOnMemoryPressureChange OnMemoryPressureChange;

    /**
     * Activate a memory and play its presentation. Effects appear at the
     * player's location; use ActivateMemoryFrom to place them on an object.
     * @return false if the memory is invalid, has no ID, or already played.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    bool ActivateMemory(UMemoryEchoDataAsset* Memory);

    /** Activate a memory, with EchoVFX spawned on Source (for example the trigger or the object). */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    bool ActivateMemoryFrom(UMemoryEchoDataAsset* Memory, AActor* Source);

    /** Start loading the memory's audio and VFX, so they are ready when it activates. */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    void PreloadPresentation(UMemoryEchoDataAsset* Memory);

    /** Fade out the audio, remove the VFX and subtitle. Call when the echo is closed. */
    UFUNCTION(BlueprintCallable, Category = "Memory Echo")
    void StopPresentation(UMemoryEchoDataAsset* Memory);

    /** True once the memory has been activated this session. */
    UFUNCTION(BlueprintPure, Category = "Memory Echo")
    bool HasMemoryPlayed(FName MemoryID) const { return ActivatedMemoryIDs.Contains(MemoryID); }

    /**
     * Replace the set of memories that count as played. UMemoryTrackingSubsystem
     * calls it after a load (so saved memories do not play again) and for a new game.
     */
    void SetPlayedMemories(const TArray<FName>& MemoryIDs) { ActivatedMemoryIDs = TSet<FName>(MemoryIDs); }

private:

    /** What is playing for one memory. */
    struct FPresentation
    {
        TWeakObjectPtr<UMemoryEchoDataAsset> Memory;
        TSharedPtr<FStreamableHandle> Load;
        TWeakObjectPtr<AActor> Source;
        TWeakObjectPtr<UAudioComponent> Audio;
        TWeakObjectPtr<UNiagaraComponent> VFX;
        int32 SubtitleId = 0; // in UWWNSSubtitleSubsystem
        bool bWantsPlay = false; // activated; plays as soon as the assets are loaded
        bool bPlaying = false;
    };

    void OnPresentationLoaded(FName MemoryID);
    void StartPresentation(FPresentation& Presentation);

    TSet<FName> ActivatedMemoryIDs;

    /** By MemoryID. The load handle keeps the assets in memory while it is here. */
    TMap<FName, FPresentation> Presentations;
};
