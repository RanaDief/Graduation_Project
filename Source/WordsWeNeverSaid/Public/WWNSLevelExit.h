#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWNSLevelExit.generated.h"

class AHUD;
class APlayerController;
class AWWNSLevelExit;
class UBoxComponent;
class UWWNSInteractableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnWWNSLevelExitEvent,
    AWWNSLevelExit*, LevelExit);

UCLASS(Blueprintable)
class WORDSWENEVERSAID_API AWWNSLevelExit : public AActor
{
    GENERATED_BODY()

public:

    AWWNSLevelExit();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Conditions")
    TArray<FName> RequiredFlags;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Conditions")
    FText RefusedSpeaker;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Conditions", meta = (MultiLine = "true"))
    FText RefusedLine;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Transition", meta = (ClampMin = "0.0"))
    float FadeSeconds = 3.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Transition", meta = (ClampMin = "0.0"))
    float HoldSeconds = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Transition")
    FLinearColor FadeColor = FLinearColor::Black;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Progression")
    FName CompletedFlag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Progression")
    TSoftObjectPtr<UWorld> NextLevel;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level Exit|Progression")
    TSoftObjectPtr<UWorld> LevelWhenNoNextLevel;

    UPROPERTY(BlueprintAssignable, Category = "Level Exit")
    FOnWWNSLevelExitEvent OnExitRefused;

    UPROPERTY(BlueprintAssignable, Category = "Level Exit")
    FOnWWNSLevelExitEvent OnExitStarted;

    UPROPERTY(BlueprintAssignable, Category = "Level Exit")
    FOnWWNSLevelExitEvent OnExitFinished;

    UFUNCTION(BlueprintPure, Category = "Level Exit")
    bool CanExit() const;

    UFUNCTION(BlueprintPure, Category = "Level Exit")
    TArray<FName> GetMissingFlags() const;

    UFUNCTION(BlueprintCallable, Category = "Level Exit")
    bool TryExit();

    UFUNCTION(BlueprintPure, Category = "Level Exit")
    bool IsExiting() const { return bExiting; }

    UFUNCTION(BlueprintPure, Category = "Level Exit")
    bool HasExited() const { return bExited; }

    UFUNCTION(BlueprintPure, Category = "Level Exit")
    UWWNSInteractableComponent* GetInteractable() const { return Interactable; }

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Level Exit")
    TObjectPtr<UBoxComponent> InteractionVolume;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Level Exit")
    TObjectPtr<UWWNSInteractableComponent> Interactable;

private:

    class UStoryProgressionSubsystem* GetStory() const;
    void FreezePlayer();
    void ReleasePlayer();
    void FinishExit();

    UFUNCTION()
    void HandleInteracted(AActor* InteractingActor);

    TWeakObjectPtr<APlayerController> FrozenController;
    TWeakObjectPtr<AHUD> HiddenHUD;
    FTimerHandle ExitTimer;
    bool bExiting = false;
    bool bExited = false;
};
