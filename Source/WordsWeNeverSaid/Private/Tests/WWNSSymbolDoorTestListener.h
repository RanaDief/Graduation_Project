#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WWNSProgressionController.h"
#include "WWNSPuzzleSymbol.h"
#include "WWNSSymbolSequencePuzzle.h"
#include "WWNSSymbolDoorTestListener.generated.h"

UCLASS(Transient, NotBlueprintable, HideDropdown)
class UWWNSSymbolDoorTestListener : public UObject
{
    GENERATED_BODY()

public:

    void Listen(AWWNSSymbolSequencePuzzle* SymbolPuzzle)
    {
        SymbolPuzzle->OnSymbolsRevealed.AddDynamic(this, &UWWNSSymbolDoorTestListener::HandleRevealed);
        SymbolPuzzle->OnDoorOpened.AddDynamic(this, &UWWNSSymbolDoorTestListener::HandleDoorOpened);
        SymbolPuzzle->GetPuzzle()->OnPuzzleSolved.AddDynamic(this, &UWWNSSymbolDoorTestListener::HandleSolved);
        for (AWWNSPuzzleSymbol* Symbol : SymbolPuzzle->Symbols)
        {
            if (Symbol)
            {
                Symbol->OnStateChanged.AddDynamic(this, &UWWNSSymbolDoorTestListener::HandleSymbolState);
            }
        }
    }

    int32 RevealedCount = 0;
    int32 DoorOpenedCount = 0;
    int32 SolvedCount = 0;
    int32 SymbolStateChanges = 0;

private:

    UFUNCTION()
    void HandleRevealed(AWWNSSymbolSequencePuzzle* SymbolPuzzle)
    {
        ++RevealedCount;
    }

    UFUNCTION()
    void HandleDoorOpened(AWWNSSymbolSequencePuzzle* SymbolPuzzle)
    {
        ++DoorOpenedCount;
    }

    UFUNCTION()
    void HandleSolved(UWWNSPuzzleComponent* Puzzle)
    {
        ++SolvedCount;
    }

    UFUNCTION()
    void HandleSymbolState(AWWNSPuzzleSymbol* Symbol, EWWNSSymbolState NewState, EWWNSSymbolState OldState)
    {
        ++SymbolStateChanges;
    }
};

UCLASS(Transient, NotBlueprintable, HideDropdown)
class UWWNSProgressionTestListener : public UObject
{
    GENERATED_BODY()

public:

    void Listen(AWWNSProgressionController* Controller)
    {
        Controller->OnPuzzleSolved.AddDynamic(this, &UWWNSProgressionTestListener::HandleSolved);
        Controller->OnDoorOpened.AddDynamic(this, &UWWNSProgressionTestListener::HandleDoorOpened);
    }

    int32 SolvedCount = 0;
    int32 DoorOpenedCount = 0;

private:

    UFUNCTION()
    void HandleSolved(AWWNSProgressionController* Controller)
    {
        ++SolvedCount;
    }

    UFUNCTION()
    void HandleDoorOpened(AWWNSProgressionController* Controller)
    {
        ++DoorOpenedCount;
    }
};
