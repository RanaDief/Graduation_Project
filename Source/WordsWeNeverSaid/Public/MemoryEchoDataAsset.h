
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MemoryEchoDataAsset.generated.h"

class UNiagaraSystem;
class USoundBase;

UCLASS(BlueprintType)
class WORDSWENEVERSAID_API UMemoryEchoDataAsset
    : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:

    // Unique identifier for this memory
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory")
    FName MemoryID;

    // Name displayed to the player or used by the UI
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory")
    FText MemoryTitle;

    // Description of the memory
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory")
    FText MemoryDescription;

    // Text or narrative associated with this memory
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory")
    FText MemoryContent;

    // IDs of clues required to unlock this memory
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory")
    TArray<FName> RequiredClueIDs;

    // ---- Presentation -------------------------------------------------------
    // Played by UMemoryEchoSubsystem when the memory activates. Every field is
    // optional: leave one empty and that part is skipped.
    // Audio and VFX are soft references so they load only when the echo is
    // about to play (Docs/05-Architecture-Design.md, section 15).

    /**
     * Voice or sound of the memory. Plays in 2D (inside the player's head) when
     * the memory activates and fades out when the echo is closed.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory|Presentation")
    TSoftObjectPtr<USoundBase> EchoAudio;

    /** Effect spawned on the object that triggered the memory, removed when the echo is closed. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory|Presentation")
    TSoftObjectPtr<UNiagaraSystem> EchoVFX;

    /**
     * Change to the player's emotional pressure when this memory plays
     * (negative calms). Broadcast as OnMemoryPressureChange for the pressure
     * system to apply.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory|Presentation")
    float PressureDelta = 0.0f;

    /**
     * Line shown at the bottom of the screen while the echo plays, if the
     * player has subtitles on. It stays for the length of EchoAudio or long
     * enough to read, whichever is longer.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Memory|Presentation", meta = (MultiLine = "true"))
    FText SubtitleText;

    /** The soft assets the presentation needs, for loading; empty fields are left out. */
    TArray<FSoftObjectPath> GetPresentationAssets() const;
};
