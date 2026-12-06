#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWNSProgressionController.generated.h"

class AWWNSProgressionController;
class AWWNSSymbolSequencePuzzle;
class UWWNSPuzzleComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnWWNSProgressionEvent,
    AWWNSProgressionController*, Controller);

/**
 * Level flow for a level's door puzzle (Docs/Gameplay/Level-Progression.md).
 * Listens to the level's symbol door and records its outcome as story flags
 * in UStoryProgressionSubsystem, so later steps and later levels can ask
 * whether it happened. Saves a checkpoint when the door has opened.
 *
 * The puzzle owns its own state (lit symbols, solved, door open); this actor
 * only turns its results into progression. Place one per level and point
 * SymbolPuzzle at the level's AWWNSSymbolSequencePuzzle.
 */
UCLASS(Blueprintable)
class WORDSWENEVERSAID_API AWWNSProgressionController : public AActor
{
    GENERATED_BODY()

public:

    AWWNSProgressionController();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Progression")
    TObjectPtr<AWWNSSymbolSequencePuzzle> SymbolPuzzle;

    /** Story flag set when the symbol puzzle is solved. None = not recorded. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
    FName PuzzleSolvedFlag;

    /** Story flag set when the door has fully opened. None = not recorded. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
    FName DoorOpenedFlag;

    /** Save a checkpoint once the door has opened. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
    bool bSaveWhenDoorOpens = true;

    /** The puzzle was solved this session (not on load). */
    UPROPERTY(BlueprintAssignable, Category = "Progression")
    FOnWWNSProgressionEvent OnPuzzleSolved;

    /** The door finished opening this session. A level loaded with the door already open does not fire it: use IsDoorOpened. */
    UPROPERTY(BlueprintAssignable, Category = "Progression")
    FOnWWNSProgressionEvent OnDoorOpened;

    /** True once DoorOpenedFlag is set, now or in an earlier session. */
    UFUNCTION(BlueprintPure, Category = "Progression")
    bool IsDoorOpened() const;

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    class UStoryProgressionSubsystem* GetStory() const;
    void SetFlag(FName Flag) const;
    void SyncWithPuzzle();

    UFUNCTION()
    void HandlePuzzleSolved(UWWNSPuzzleComponent* Puzzle);

    UFUNCTION()
    void HandleDoorOpened(AWWNSSymbolSequencePuzzle* Puzzle);
};
