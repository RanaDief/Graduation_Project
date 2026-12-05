#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WWNSEmotionalPressureSubsystem.generated.h"

class AHUD;
class APlayerController;
class SWidget;
class UGameViewportClient;
class UMemoryEchoDataAsset;
class UWorld;
struct FActorsInitializedParams;

UENUM(BlueprintType)
enum class EWWNSPressureStage : uint8
{
    Low,
    Medium,
    High,
    Maximum
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnPressureChanged,
    float, NewPressure,
    float, OldPressure,
    FName, Source);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnPressureThresholdReached,
    EWWNSPressureStage, NewStage,
    EWWNSPressureStage, OldStage);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPressureCritical);

UCLASS()
class WORDSWENEVERSAID_API UWWNSEmotionalPressureSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    static constexpr float MaxPressure = 100.0f;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintAssignable, Category = "Emotional Pressure")
    FOnPressureChanged OnPressureChanged;

    UPROPERTY(BlueprintAssignable, Category = "Emotional Pressure")
    FOnPressureThresholdReached OnPressureThresholdReached;

    UPROPERTY(BlueprintAssignable, Category = "Emotional Pressure")
    FOnPressureCritical OnPressureCritical;

    UFUNCTION(BlueprintCallable, Category = "Emotional Pressure")
    void AddPressure(float Amount, FName Source = NAME_None);

    UFUNCTION(BlueprintCallable, Category = "Emotional Pressure")
    void ReducePressure(float Amount, FName Source = NAME_None);

    UFUNCTION(BlueprintCallable, Category = "Emotional Pressure")
    void SetPressure(float NewPressure, FName Source = NAME_None);

    UFUNCTION(BlueprintCallable, Category = "Emotional Pressure")
    void ResetPressure();

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure")
    float GetCurrentPressure() const { return Pressure; }

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure")
    float GetPressureAlpha() const { return Pressure / MaxPressure; }

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure")
    EWWNSPressureStage GetStage() const { return Stage; }

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure")
    bool IsCollapsing() const { return bCollapsing; }

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure")
    static EWWNSPressureStage GetStageForPressure(float Value);

    void UpdateDebugDisplay() const;

private:

    void ApplyPressure(float NewPressure, FName Source);

    UFUNCTION()
    void HandleMemoryPressure(UMemoryEchoDataAsset* Memory, float PressureDelta);

    void HandleWorldActorsInitialized(const FActorsInitializedParams& Params);
    void BeginCollapse();
    void FinishCollapse();
    void ClearCollapse(bool bClearFade);
    void FreezePlayer();
    void ReleasePlayer();
    void ShowCurtain();
    void HideCurtain();
    float GetCurtainAlpha() const;

    float Pressure = 0.0f;
    EWWNSPressureStage Stage = EWWNSPressureStage::Low;
    bool bCollapsing = false;

    TWeakObjectPtr<APlayerController> FrozenController;
    TWeakObjectPtr<AHUD> HiddenHUD;

    TSharedPtr<SWidget> Curtain;
    TWeakPtr<SWidget> FocusBeforeCurtain;
    TWeakObjectPtr<UGameViewportClient> CurtainViewport;
    double CollapseStartSeconds = 0.0;
    float CollapseFadeSeconds = 0.0f;
    bool bCollapseFadeDone = false;

    FTimerHandle CollapseTimer;
    FDelegateHandle WorldInitializedHandle;
};
