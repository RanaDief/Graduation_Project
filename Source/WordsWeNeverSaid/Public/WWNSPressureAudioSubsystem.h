#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "WWNSEmotionalPressureSubsystem.h"
#include "WWNSPressureSettings.h"
#include "WWNSPressureAudioSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

UCLASS()
class WORDSWENEVERSAID_API UWWNSPressureAudioSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:

    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    int32 GetLayerCount() const { return Layers.Num(); }

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    FName GetLayerName(int32 Index) const;

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    float GetLayerVolume(int32 Index) const;

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    float GetLayerPitch(int32 Index) const;

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    bool IsLayerPlaying(int32 Index) const;

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    static float GetLayerTargetVolume(const FWWNSPressureAudioLayer& Layer, float Pressure);

    UFUNCTION(BlueprintPure, Category = "Emotional Pressure|Audio")
    static float GetLayerTargetPitch(const FWWNSPressureAudioLayer& Layer, float Pressure);

    static float StepVolume(float Current, float Target, float FullVolume, float DeltaSeconds, float RiseSeconds, float FallSeconds);

    void ReloadLayers();
    void Advance(float DeltaSeconds);

    virtual void Tick(float DeltaTime) override;
    virtual ETickableTickType GetTickableTickType() const override;
    virtual bool IsTickable() const override { return bActive; }
    virtual bool IsTickableWhenPaused() const override { return false; }
    virtual UWorld* GetTickableGameObjectWorld() const override;
    virtual TStatId GetStatId() const override;

private:

    struct FLayerState
    {
        FWWNSPressureAudioLayer Config;
        TWeakObjectPtr<UAudioComponent> Component;
        float Volume = 0.0f;
        float Pitch = 1.0f;
        bool bLoadFailed = false;
    };

    UFUNCTION()
    void HandlePressureChanged(float NewPressure, float OldPressure, FName Source);

    static float GetLayerAlpha(const FWWNSPressureAudioLayer& Layer, float Pressure);
    void UpdateComponent(FLayerState& Layer);
    void StopLayer(FLayerState& Layer);

    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundBase>> LoadedSounds;

    TArray<FLayerState> Layers;
    TWeakObjectPtr<UWorld> PlayingWorld;
    float Pressure = 0.0f;
    bool bActive = false;
};
