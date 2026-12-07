#include "WWNSPressureAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "WWNSLog.h"

bool UWWNSPressureAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UWWNSPressureAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ReloadLayers();
    if (UWWNSEmotionalPressureSubsystem* PressureSystem = Collection.InitializeDependency<UWWNSEmotionalPressureSubsystem>())
    {
        Pressure = PressureSystem->GetCurrentPressure();
        PressureSystem->OnPressureChanged.AddDynamic(this, &UWWNSPressureAudioSubsystem::HandlePressureChanged);
    }
}

void UWWNSPressureAudioSubsystem::Deinitialize()
{
    if (const UGameInstance* GameInstance = GetGameInstance())
    {
        if (UWWNSEmotionalPressureSubsystem* PressureSystem = GameInstance->GetSubsystem<UWWNSEmotionalPressureSubsystem>())
        {
            PressureSystem->OnPressureChanged.RemoveAll(this);
        }
    }
    for (FLayerState& Layer : Layers)
    {
        StopLayer(Layer);
    }
    Layers.Reset();
    LoadedSounds.Reset();
    bActive = false;
    Super::Deinitialize();
}

void UWWNSPressureAudioSubsystem::ReloadLayers()
{
    for (FLayerState& Layer : Layers)
    {
        StopLayer(Layer);
    }
    Layers.Reset();
    LoadedSounds.Reset();

    for (const FWWNSPressureAudioLayer& Config : UWWNSPressureSettings::Get()->AudioLayers)
    {
        FLayerState& Layer = Layers.AddDefaulted_GetRef();
        Layer.Config = Config;
        Layer.Pitch = Config.PitchAtStart;
        LoadedSounds.Add(nullptr);
    }
    bActive = Layers.Num() > 0 && Pressure > 0.0f;
}

FName UWWNSPressureAudioSubsystem::GetLayerName(int32 Index) const
{
    return Layers.IsValidIndex(Index) ? Layers[Index].Config.LayerName : NAME_None;
}

float UWWNSPressureAudioSubsystem::GetLayerVolume(int32 Index) const
{
    return Layers.IsValidIndex(Index) ? Layers[Index].Volume : 0.0f;
}

float UWWNSPressureAudioSubsystem::GetLayerPitch(int32 Index) const
{
    return Layers.IsValidIndex(Index) ? Layers[Index].Pitch : 1.0f;
}

bool UWWNSPressureAudioSubsystem::IsLayerPlaying(int32 Index) const
{
    const UAudioComponent* Component = Layers.IsValidIndex(Index) ? Layers[Index].Component.Get() : nullptr;
    return Component && Component->IsPlaying();
}

float UWWNSPressureAudioSubsystem::GetLayerAlpha(const FWWNSPressureAudioLayer& Layer, float InPressure)
{
    if (InPressure <= Layer.StartPressure)
    {
        return 0.0f;
    }
    if (Layer.FullPressure <= Layer.StartPressure)
    {
        return 1.0f;
    }
    return FMath::Clamp((InPressure - Layer.StartPressure) / (Layer.FullPressure - Layer.StartPressure), 0.0f, 1.0f);
}

float UWWNSPressureAudioSubsystem::GetLayerTargetVolume(const FWWNSPressureAudioLayer& Layer, float InPressure)
{
    return Layer.VolumeAtFull * GetLayerAlpha(Layer, InPressure);
}

float UWWNSPressureAudioSubsystem::GetLayerTargetPitch(const FWWNSPressureAudioLayer& Layer, float InPressure)
{
    return FMath::Lerp(Layer.PitchAtStart, Layer.PitchAtFull, GetLayerAlpha(Layer, InPressure));
}

float UWWNSPressureAudioSubsystem::StepVolume(float Current, float Target, float FullVolume, float DeltaSeconds, float RiseSeconds, float FallSeconds)
{
    if (DeltaSeconds <= 0.0f || FMath::IsNearlyEqual(Current, Target))
    {
        return DeltaSeconds > 0.0f ? Target : Current;
    }
    const float Seconds = FMath::Max(Target > Current ? RiseSeconds : FallSeconds, KINDA_SMALL_NUMBER);
    const float MaxStep = FMath::Max(FullVolume, KINDA_SMALL_NUMBER) * DeltaSeconds / Seconds;
    return Current + FMath::Clamp(Target - Current, -MaxStep, MaxStep);
}

void UWWNSPressureAudioSubsystem::HandlePressureChanged(float NewPressure, float OldPressure, FName Source)
{
    Pressure = NewPressure;
    if (Layers.Num() > 0)
    {
        bActive = true;
    }
}

void UWWNSPressureAudioSubsystem::Tick(float DeltaTime)
{
    Advance(DeltaTime);
}

void UWWNSPressureAudioSubsystem::Advance(float DeltaSeconds)
{
    const UGameInstance* GameInstance = GetGameInstance();
    UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
    if (World != PlayingWorld.Get())
    {
        for (FLayerState& Layer : Layers)
        {
            StopLayer(Layer);
            Layer.Volume = 0.0f;
        }
        PlayingWorld = World;
    }

    const UWWNSPressureSettings* Settings = UWWNSPressureSettings::Get();
    bool bAnyAudible = false;
    for (int32 Index = 0; Index < Layers.Num(); ++Index)
    {
        FLayerState& Layer = Layers[Index];
        const float TargetVolume = GetLayerTargetVolume(Layer.Config, Pressure);
        const bool bWasSilent = Layer.Volume <= 0.0f;
        Layer.Volume = StepVolume(Layer.Volume, TargetVolume, Layer.Config.VolumeAtFull, DeltaSeconds, Settings->AudioRiseSeconds, Settings->AudioFallSeconds);
        const float TargetPitch = GetLayerTargetPitch(Layer.Config, Pressure);
        const float PitchRange = FMath::Abs(Layer.Config.PitchAtFull - Layer.Config.PitchAtStart);
        Layer.Pitch = bWasSilent ? TargetPitch
            : FMath::FInterpConstantTo(Layer.Pitch, TargetPitch, DeltaSeconds, PitchRange / FMath::Max(Settings->AudioRiseSeconds, KINDA_SMALL_NUMBER));
        bAnyAudible |= Layer.Volume > 0.0f || TargetVolume > 0.0f;

        if (Layer.Volume > 0.0f && !Layer.bLoadFailed && !LoadedSounds[Index] && !Layer.Config.Sound.IsNull())
        {
            LoadedSounds[Index] = Layer.Config.Sound.LoadSynchronous();
            if (!LoadedSounds[Index])
            {
                Layer.bLoadFailed = true;
                UE_LOG(LogWWNSPressure, Warning, TEXT("Pressure audio layer '%s': sound %s could not be loaded."),
                    *Layer.Config.LayerName.ToString(), *Layer.Config.Sound.ToString());
            }
        }
        if (LoadedSounds[Index])
        {
            if (!Layer.Component.IsValid() && Layer.Volume > 0.0f && World && World->HasBegunPlay())
            {
                Layer.Component = UGameplayStatics::SpawnSound2D(World, LoadedSounds[Index], Layer.Volume, Layer.Pitch, 0.0f, nullptr, false, false);
                if (Layer.Component.IsValid())
                {
                    UE_LOG(LogWWNSPressure, Log, TEXT("Pressure audio layer '%s' started at pressure %.0f."), *Layer.Config.LayerName.ToString(), Pressure);
                }
            }
            UpdateComponent(Layer);
        }
    }
    bActive = bAnyAudible;
}

void UWWNSPressureAudioSubsystem::UpdateComponent(FLayerState& Layer)
{
    UAudioComponent* Component = Layer.Component.Get();
    if (!Component)
    {
        return;
    }
    if (Layer.Volume <= 0.0f)
    {
        UE_LOG(LogWWNSPressure, Log, TEXT("Pressure audio layer '%s' stopped."), *Layer.Config.LayerName.ToString());
        StopLayer(Layer);
        return;
    }
    Component->SetVolumeMultiplier(Layer.Volume);
    Component->SetPitchMultiplier(Layer.Pitch);
}

void UWWNSPressureAudioSubsystem::StopLayer(FLayerState& Layer)
{
    if (UAudioComponent* Component = Layer.Component.Get())
    {
        Component->Stop();
        Component->DestroyComponent();
    }
    Layer.Component.Reset();
}

ETickableTickType UWWNSPressureAudioSubsystem::GetTickableTickType() const
{
    return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

UWorld* UWWNSPressureAudioSubsystem::GetTickableGameObjectWorld() const
{
    const UGameInstance* GameInstance = GetGameInstance();
    return GameInstance ? GameInstance->GetWorld() : nullptr;
}

TStatId UWWNSPressureAudioSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UWWNSPressureAudioSubsystem, STATGROUP_Tickables);
}
