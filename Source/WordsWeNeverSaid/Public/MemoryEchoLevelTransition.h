
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MemoryEchoLevelTransition.generated.h"

class AMemoryEchoTrigger;
class UWorld;

/**
 * Sends the player on to another level once every listed memory echo has
 * played, e.g. from the hospital room to the corridor after the photo, clock
 * and bracelet memories have lit all three door symbols.
 *
 * After the last echo finishes it waits DelaySeconds (time for the return
 * lines), fades the screen to black over FadeSeconds, sets StoryFlag and opens
 * NextLevel.
 */
UCLASS()
class WORDSWENEVERSAID_API AMemoryEchoLevelTransition : public AActor
{
    GENERATED_BODY()

public:

    AMemoryEchoLevelTransition();

    /** Every one of these must have played. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition")
    TArray<TObjectPtr<AMemoryEchoTrigger>> Triggers;

    /** The level to open, e.g. L_Level1_Corridor. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition")
    TSoftObjectPtr<UWorld> NextLevel;

    /** Seconds between the last echo finishing and the fade starting. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition", meta = (ClampMin = "0.0"))
    float DelaySeconds = 6.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition", meta = (ClampMin = "0.0"))
    float FadeSeconds = 2.0f;

    /** Story flag set just before the level changes. None sets nothing. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition")
    FName StoryFlag = TEXT("L1_CorridorUnlocked");

    /** Start the transition now, whatever the triggers say. */
    UFUNCTION(BlueprintCallable, Category = "Transition")
    void StartTransition();

protected:

    virtual void BeginPlay() override;

private:

    UFUNCTION()
    void HandleEchoFinished(AMemoryEchoTrigger* Trigger);

    void BeginFade();
    void OpenNextLevel();

    FTimerHandle Timer;
    bool bStarted = false;
};
