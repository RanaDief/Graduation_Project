#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWNSPuzzleComponent.h"
#include "WWNSSymbolSequencePuzzle.generated.h"

class AWWNSPuzzleSymbol;
class AWWNSSymbolSequencePuzzle;
class UAudioComponent;
class UMemoryEchoDataAsset;
class USoundBase;
class UWWNSSymbolPuzzleConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnWWNSSymbolPuzzleEvent,
    AWWNSSymbolSequencePuzzle*, SymbolPuzzle);

UCLASS(Blueprintable)
class WORDSWENEVERSAID_API AWWNSSymbolSequencePuzzle : public AActor
{
    GENERATED_BODY()

public:

    AWWNSSymbolSequencePuzzle();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol Puzzle")
    TObjectPtr<UWWNSSymbolPuzzleConfig> Config;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Symbol Puzzle")
    TArray<TObjectPtr<AWWNSPuzzleSymbol>> Symbols;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Symbol Puzzle|Door")
    TObjectPtr<AActor> Door;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol Puzzle|Door")
    FVector DoorOpenOffset = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol Puzzle|Door")
    FRotator DoorOpenRotation = FRotator(0.0, 90.0, 0.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol Puzzle|Door", meta = (ClampMin = "0.0"))
    float DoorOpenSeconds = 2.0f;

    UPROPERTY(BlueprintAssignable, Category = "Symbol Puzzle")
    FOnWWNSSymbolPuzzleEvent OnSymbolsRevealed;

    UPROPERTY(BlueprintAssignable, Category = "Symbol Puzzle")
    FOnWWNSSymbolPuzzleEvent OnDoorOpened;

    UFUNCTION(BlueprintCallable, Category = "Symbol Puzzle")
    void RevealSymbols();

    UFUNCTION(BlueprintCallable, Category = "Symbol Puzzle")
    void OpenDoor();

    UFUNCTION(BlueprintPure, Category = "Symbol Puzzle")
    UWWNSPuzzleComponent* GetPuzzle() const { return Puzzle; }

    UFUNCTION(BlueprintPure, Category = "Symbol Puzzle")
    bool AreSymbolsRevealed() const { return bRevealed; }

    UFUNCTION(BlueprintPure, Category = "Symbol Puzzle")
    bool IsRejecting() const { return bRejecting; }

    UFUNCTION(BlueprintPure, Category = "Symbol Puzzle")
    bool IsDoorOpen() const { return bDoorOpen; }

    UFUNCTION(BlueprintPure, Category = "Symbol Puzzle")
    bool IsDoorOpening() const { return bDoorOpening; }

    virtual void Tick(float DeltaSeconds) override;

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Symbol Puzzle")
    TObjectPtr<UWWNSPuzzleComponent> Puzzle;

private:

    void ApplyConfig();
    void CheckSetup() const;
    bool ShouldStartRevealed() const;
    void SyncSymbols();
    void HandleSymbolPressed(AWWNSPuzzleSymbol* Symbol);
    void FinishRejection();
    void ShowNextSolvedLine();
    void SetDoorAlpha(float Alpha);
    void FinishDoor();
    void PlaySound(USoundBase* Sound, const AActor* At) const;
    void StopVoice();
    AWWNSPuzzleSymbol* FindSymbol(FName StepID) const;

    UFUNCTION()
    void HandleStepCompleted(UWWNSPuzzleComponent* InPuzzle, FName StepID);

    UFUNCTION()
    void HandlePuzzleFailed(UWWNSPuzzleComponent* InPuzzle, int32 FailedAttempts, float PressureDelta);

    UFUNCTION()
    void HandleStepsReset(UWWNSPuzzleComponent* InPuzzle);

    UFUNCTION()
    void HandlePuzzleSolved(UWWNSPuzzleComponent* InPuzzle);

    UFUNCTION()
    void HandleStateChanged(UWWNSPuzzleComponent* InPuzzle, EWWNSPuzzleState NewState, EWWNSPuzzleState OldState);

    UFUNCTION()
    void HandleMemoryActivated(UMemoryEchoDataAsset* Memory);

    TWeakObjectPtr<AWWNSPuzzleSymbol> PressedSymbol;
    FTransform ClosedDoorTransform;
    FTimerHandle RejectTimer;
    FTimerHandle LineTimer;
    TWeakObjectPtr<UAudioComponent> VoiceAudio;
    int32 NextLine = 0;
    float DoorAlpha = 0.0f;
    bool bRevealed = false;
    bool bRejecting = false;
    bool bDoorOpening = false;
    bool bDoorOpen = false;
};
