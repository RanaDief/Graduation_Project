#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WWNSSymbolPuzzleConfig.generated.h"

class UMemoryEchoDataAsset;
class USoundBase;

USTRUCT(BlueprintType)
struct WORDSWENEVERSAID_API FWWNSSymbolPuzzleLine
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FText Speaker;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (MultiLine = "true"))
    FText Text;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
    float Seconds = 0.0f;
};

UCLASS(BlueprintType)
class WORDSWENEVERSAID_API UWWNSSymbolPuzzleConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    FName PuzzleID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Puzzle")
    TArray<FName> Sequence;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reveal")
    TObjectPtr<UMemoryEchoDataAsset> RevealMemory;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wrong Symbol", meta = (ClampMin = "0.0"))
    float PressurePerFailure = 5.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wrong Symbol", meta = (ClampMin = "0.0"))
    float MaxFailurePressure = 15.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wrong Symbol", meta = (ClampMin = "0.0"))
    float RejectSeconds = 0.8f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Solved")
    TArray<FWWNSSymbolPuzzleLine> SolvedLines;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TObjectPtr<USoundBase> CorrectSound;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TObjectPtr<USoundBase> WrongSound;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TObjectPtr<USoundBase> SolvedSound;
};
