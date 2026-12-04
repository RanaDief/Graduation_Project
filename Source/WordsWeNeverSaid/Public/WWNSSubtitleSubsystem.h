#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "WWNSSubtitleSubsystem.generated.h"

class UWWNSSubtitleWidget;
class UWorld;

/** Which line wins when two want the screen at once. */
UENUM(BlueprintType)
enum class EWWNSSubtitlePriority : uint8
{
    /** Ambient lines, barks. */
    Low,
    /** Memory echoes, flashbacks. */
    Normal,
    /** Cutscenes and dialogue. */
    High
};

/** One subtitle line. */
USTRUCT(BlueprintType)
struct WORDSWENEVERSAID_API FWWNSSubtitle
{
    GENERATED_BODY()

    /** Returned by ShowSubtitle; pass it to ClearSubtitle. 0 means no line. */
    UPROPERTY(BlueprintReadOnly, Category = "Subtitles")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Subtitles")
    FText Text;

    /** Who is speaking; empty for none. */
    UPROPERTY(BlueprintReadOnly, Category = "Subtitles")
    FText Speaker;

    /** Seconds the line stays, or negative to stay until cleared. */
    UPROPERTY(BlueprintReadOnly, Category = "Subtitles")
    float Duration = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Subtitles")
    EWWNSSubtitlePriority Priority = EWWNSSubtitlePriority::Normal;

    bool IsValid() const { return Id != 0; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWWNSSubtitleChanged, const FWWNSSubtitle&, Subtitle);

/**
 * The game's subtitles. Anything that speaks (memory echoes, cutscenes,
 * flashbacks, dialogue) sends its lines here, and one widget shows them.
 *
 *  - One line is on screen at a time. A new line replaces the current one if
 *    its priority is the same or higher; a lower-priority line waits and
 *    shows when the current one ends.
 *  - Lines time out on their own (game time: they hold while the game is
 *    paused), or stay until ClearSubtitle when Duration is negative.
 *  - The widget is the class in Project Settings > Game > WWNS Settings >
 *    Subtitles (WBP_Subtitles); it applies the player's subtitle settings.
 *  - Everything is cleared when the map changes.
 *
 * Docs/UI/Subtitles.md
 */
UCLASS()
class WORDSWENEVERSAID_API UWWNSSubtitleSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:

    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /**
     * Show a line.
     * @param Duration  Seconds on screen. 0 = long enough to read it;
     *                  negative = until ClearSubtitle.
     * @return The line's id, for ClearSubtitle; 0 if Text is empty.
     */
    UFUNCTION(BlueprintCallable, Category = "Subtitles", meta = (AdvancedDisplay = "Speaker,Priority"))
    int32 ShowSubtitle(const FText& Text, float Duration = 0.0f, const FText& Speaker = FText::GetEmpty(),
        EWWNSSubtitlePriority Priority = EWWNSSubtitlePriority::Normal);

    /** Remove a line, whether it is on screen or still waiting. Unknown ids are ignored. */
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void ClearSubtitle(int32 Id);

    /** Remove every line, e.g. when a cutscene is skipped. */
    UFUNCTION(BlueprintCallable, Category = "Subtitles")
    void ClearAllSubtitles();

    /** The line on screen; Id is 0 when there is none. */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    FWWNSSubtitle GetCurrentSubtitle() const { return Current; }

    /** True while the line is on screen or waiting. */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    bool IsSubtitleActive(int32 Id) const;

    /** Seconds a reader needs for Text (3 to 12 s). */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    static float GetReadingSeconds(const FText& Text);

    /** Broadcast whenever the line on screen changes; Id 0 means the screen is clear. */
    UPROPERTY(BlueprintAssignable, Category = "Subtitles")
    FOnWWNSSubtitleChanged OnSubtitleChanged;

    // FTickableGameObject
    virtual void Tick(float DeltaTime) override;
    virtual ETickableTickType GetTickableTickType() const override;
    virtual bool IsTickable() const override { return Current.IsValid() && Remaining > 0.0f; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;

private:

    void SetCurrent(const FWWNSSubtitle& Line);
    void ShowNextQueued();
    void UpdateWidget();
    UWWNSSubtitleWidget* EnsureWidget();
    void OnPostLoadMap(UWorld* World);

    FWWNSSubtitle Current;
    float Remaining = 0.0f;
    /** Waiting lines, highest priority first, then oldest first. */
    TArray<FWWNSSubtitle> Queue;
    int32 NextId = 1;

    UPROPERTY(Transient)
    TObjectPtr<UWWNSSubtitleWidget> Widget;

    bool bWarnedNoWidget = false;
    FDelegateHandle PostLoadMapHandle;
};
