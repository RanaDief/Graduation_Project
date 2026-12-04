
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MemoryEchoSubsystem.generated.h"

class AActor;
class SWWNSSubtitleLine;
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

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMemorySubtitle,
    UMemoryEchoDataAsset*, Memory,
    const FText&, Text
);

/**
 * Owns the Memory Echo rules and plays a memory's presentation.
 *
 *   Trigger (or Blueprint) -> ActivateMemory -> OnMemoryActivated   (UI: BP_MemoryEchoPresentationComponent)
 *                                            -> OnMemoryPressureChange (pressure system, when it exists)
 *                                            -> EchoAudio, EchoVFX, subtitle (played here)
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
     * Broadcast when an echo's subtitle appears, and with empty text when it
     * goes. Sent whether or not the player has subtitles on; the built-in
     * subtitle line follows the player's settings.
     */
    UPROPERTY(BlueprintAssignable, Category = "Memory Echo")
    FOnMemorySubtitle OnMemorySubtitle;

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

private:

    /** What is playing for one memory. */
    struct FPresentation
    {
        TWeakObjectPtr<UMemoryEchoDataAsset> Memory;
        TSharedPtr<FStreamableHandle> Load;
        TWeakObjectPtr<AActor> Source;
        TWeakObjectPtr<UAudioComponent> Audio;
        TWeakObjectPtr<UNiagaraComponent> VFX;
        bool bWantsPlay = false; // activated; plays as soon as the assets are loaded
        bool bPlaying = false;
    };

    void OnPresentationLoaded(FName MemoryID);
    void StartPresentation(FPresentation& Presentation);
    void ShowSubtitle(UMemoryEchoDataAsset* Memory, float Seconds);
    void HideSubtitle(UMemoryEchoDataAsset* Memory);

    TSet<FName> ActivatedMemoryIDs;

    /** By MemoryID. The load handle keeps the assets in memory while it is here. */
    TMap<FName, FPresentation> Presentations;

    TSharedPtr<SWWNSSubtitleLine> SubtitleWidget;
    FName SubtitleMemoryID;
    FTimerHandle SubtitleTimer;
};
