#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MemoryEchoScene.generated.h"

class ALevelSequenceActor;
class ULevelSequence;
class ULevelSequencePlayer;
class SMemorySubtitle;
class SWidget;
class UMediaPlayer;
class UMediaSource;
class UMediaSoundComponent;
class UMediaTexture;

/** One subtitle line in a memory scene. */
USTRUCT(BlueprintType)
struct FMemorySceneLine
{
    GENERATED_BODY()

    /** Seconds from the start of the scene (or of the return, for ReturnLines). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene", meta = (ClampMin = "0.0"))
    float StartTime = 0.0f;

    /** How long the line stays on screen. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene", meta = (ClampMin = "0.1"))
    float Duration = 3.0f;

    /** Who is speaking. Empty for stage directions such as "(laughing)". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene")
    FText Speaker;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene", meta = (MultiLine = "true"))
    FText Text;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMemorySceneEvent);

/**
 * A short playable memory: a full-screen video or a Level Sequence, plus the
 * subtitle lines spoken in it. Used by AMemoryEchoTrigger when a memory should be lived through as a
 * small scene rather than read from the memory screen.
 *
 * The scene itself (set dressing, cast, camera, choreography) is authored in
 * the Level Sequence, so it can be changed in Sequencer without code. This
 * actor only plays it, shows the subtitles and reports when it is ending, so
 * the trigger can close the view before the camera returns to the player.
 *
 * Flow with a trigger:
 *     darkness closes -> PlayScene -> darkness opens on the memory
 *     -> OnSceneEnding (EndLeadSeconds before the end) -> darkness closes
 *     -> StopScene (camera back to the player) -> darkness opens -> ReturnLines
 */
UCLASS()
class WORDSWENEVERSAID_API AMemoryEchoScene : public AActor
{
    GENERATED_BODY()

public:

    AMemoryEchoScene();

    /**
     * A pre-rendered memory, played full screen with its own sound. Takes
     * priority over Sequence. Use a .webm (VP9/Opus) under Content/Movies so it
     * plays on every platform; the player cannot move or look while it plays.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene")
    TObjectPtr<UMediaSource> Video;

    /** The memory to play when there is no Video. Its camera cut track decides what the player sees. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene")
    TObjectPtr<ULevelSequence> Sequence;

    /** Subtitles shown while the sequence plays, timed from its start. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene")
    TArray<FMemorySceneLine> Lines;

    /** Lines shown once the player is back, timed from StopScene. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene")
    TArray<FMemorySceneLine> ReturnLines;

    /** OnSceneEnding fires this many seconds before the sequence ends. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene", meta = (ClampMin = "0.0"))
    float EndLeadSeconds = 3.0f;

    /** Fade time for each subtitle line. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene|Subtitles", meta = (ClampMin = "0.0"))
    float SubtitleFadeSeconds = 0.35f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene|Subtitles")
    FLinearColor SpeakerColor = FLinearColor(1.0f, 0.78f, 0.52f, 1.0f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Scene|Subtitles")
    FLinearColor TextColor = FLinearColor(1.0f, 0.97f, 0.92f, 1.0f);

    /** Fires EndLeadSeconds before the sequence ends (or at once if it is shorter). */
    UPROPERTY(BlueprintAssignable, Category = "Memory Scene")
    FOnMemorySceneEvent OnSceneEnding;

    /** Fires when the sequence reaches its end. It holds the last frame until StopScene. */
    UPROPERTY(BlueprintAssignable, Category = "Memory Scene")
    FOnMemorySceneEvent OnSceneFinished;

    /**
     * Start the memory. The camera cuts to the sequence's camera and the
     * player's movement, look input and pawn are disabled until StopScene.
     * @return false if there is no sequence or it is already playing.
     */
    UFUNCTION(BlueprintCallable, Category = "Memory Scene")
    bool PlayScene();

    /** End the memory and hand the camera back to the player, then show ReturnLines. */
    UFUNCTION(BlueprintCallable, Category = "Memory Scene")
    void StopScene();

    UFUNCTION(BlueprintPure, Category = "Memory Scene")
    bool IsScenePlaying() const { return bScenePlaying; }

protected:

    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    UFUNCTION()
    void HandleSequenceFinished();

    bool PlayVideo();
    void StopVideo();
    void SetPlayerInputIgnored(bool bIgnored);

    UFUNCTION()
    void HandleVideoOpenFailed(FString FailedUrl);

    void EnsureSubtitleWidget();
    void RemoveSubtitleWidget();

    /** Shows whichever line of Source is active at Time, fading it in and out. */
    void UpdateSubtitles(const TArray<FMemorySceneLine>& Source, float Time);

    UPROPERTY(Transient)
    TObjectPtr<ALevelSequenceActor> SequenceActor;

    UPROPERTY(Transient)
    TObjectPtr<ULevelSequencePlayer> SequencePlayer;

    UPROPERTY(Transient)
    TObjectPtr<UMediaPlayer> MediaPlayer;

    UPROPERTY(Transient)
    TObjectPtr<UMediaTexture> MediaTexture;

    UPROPERTY(Transient)
    TObjectPtr<UMediaSoundComponent> MediaSound;

    TSharedPtr<SWidget> VideoWidget;
    TSharedPtr<struct FSlateBrush> VideoBrush;

    TSharedPtr<SMemorySubtitle> SubtitleWidget;

    bool bScenePlaying = false;
    bool bEndingSent = false;
    bool bShowingReturnLines = false;
    float ReturnElapsed = 0.0f;
};
