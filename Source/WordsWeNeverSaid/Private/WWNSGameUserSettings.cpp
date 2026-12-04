#include "WWNSGameUserSettings.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "Misc/App.h"
#include "Rendering/SlateRenderer.h"
#include "RenderUtils.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "WWNSLog.h"
#include "WWNSSettingsConfig.h"

FOnWWNSSettingsApplied UWWNSGameUserSettings::OnSettingsApplied;

namespace
{
    void SetCVar(const TCHAR* Name, int32 Value)
    {
        if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            Var->Set(Value, ECVF_SetByGameSetting);
        }
    }

    void SetCVar(const TCHAR* Name, float Value)
    {
        if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            Var->Set(Value, ECVF_SetByGameSetting);
        }
    }

    UEnhancedInputUserSettings* GetInputUserSettings(const ULocalPlayer* LocalPlayer)
    {
        const UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer
            ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer) : nullptr;
        return Subsystem ? Subsystem->GetUserSettings() : nullptr;
    }

    const FPlayerKeyMapping* FindMapping(UEnhancedInputUserSettings* Settings, FName MappingName, const FKey& DefaultKey)
    {
        const UEnhancedPlayerMappableKeyProfile* Profile = Settings ? Settings->GetActiveKeyProfile() : nullptr;
        const FKeyMappingRow* Row = Profile ? Profile->GetPlayerMappingRows().Find(MappingName) : nullptr;
        if (!Row)
        {
            return nullptr;
        }
        for (const FPlayerKeyMapping& Mapping : Row->Mappings)
        {
            if (Mapping.GetDefaultKey() == DefaultKey)
            {
                return &Mapping;
            }
        }
        return nullptr;
    }
}

UWWNSGameUserSettings::UWWNSGameUserSettings()
{
    SetCustomToDefaults();
}

UWWNSGameUserSettings* UWWNSGameUserSettings::Get()
{
    return GEngine ? Cast<UWWNSGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UWWNSGameUserSettings::SetCustomToDefaults()
{
    FieldOfView = 90.0f;
    Brightness = 0.5f;
    bShowReticle = true;
    bShowInteractionPrompts = true;
    bShowInspectionHints = true;

    AntiAliasingMethod = 4;
    bAmbientOcclusion = true;
    bMotionBlur = false;
    bChromaticAberration = true;
    bDepthOfField = true;
    bFilmGrain = true;
    bBloom = true;
    bLensFlares = true;
    bRayTracing = false;

    MasterVolume = 1.0f;
    MusicVolume = 1.0f;
    SFXVolume = 1.0f;
    AmbienceVolume = 1.0f;
    VoiceVolume = 1.0f;
    bMuteWhenUnfocused = true;

    MouseSensitivity = 1.0f;
    bInvertLookY = false;
    bInvertLookX = false;

    bSubtitles = true;
    SubtitleSize = 1;
    SubtitleBackground = 1;
    InterfaceScale = 1.0f;
    ColorBlindMode = 0;
    ColorBlindStrength = 10;
    CameraShakeScale = 1.0f;
    DistortionIntensity = 1.0f;
    bReduceFlashing = false;
}

void UWWNSGameUserSettings::SetToDefaults()
{
    Super::SetToDefaults();
    SetCustomToDefaults();
}

void UWWNSGameUserSettings::ApplyNonResolutionSettings()
{
    Super::ApplyNonResolutionSettings();
    ApplyCustomSettings();
}

bool UWWNSGameUserSettings::IsRayTracingAvailable()
{
    return IsRayTracingEnabled();
}

void UWWNSGameUserSettings::AutoDetectQualityOnFirstRun()
{
    static constexpr int32 CurrentAutoDetectVersion = 1;

    // The editor keeps its own scalability; a benchmark there would change the editor's.
    if (GIsEditor || AutoDetectVersion >= CurrentAutoDetectVersion)
    {
        return;
    }

    RunHardwareBenchmark();
    ApplyHardwareBenchmarkResults(); // applies the detected preset and saves
    AutoDetectVersion = CurrentAutoDetectVersion;
    SaveSettings();

    UE_LOG(LogWWNSPlayer, Log, TEXT("First run: detected graphics quality %d (CPU %.0f, GPU %.0f)"),
        GetOverallScalabilityLevel(), GetLastCPUBenchmarkResult(), GetLastGPUBenchmarkResult());
}

void UWWNSGameUserSettings::ApplyCustomSettings(const UObject* WorldContext)
{
    // Brightness: neutral keeps the standard sRGB curve; otherwise a display gamma.
    SetCVar(TEXT("r.TonemapperGamma"), FMath::Abs(Brightness - 0.5f) < 0.01f ? 0.0f : 1.7f + Brightness);

    // Post-processing. Set at game-setting priority so scalability changes do not undo them.
    SetCVar(TEXT("r.AntiAliasingMethod"), AntiAliasingMethod);
    SetCVar(TEXT("r.AmbientOcclusionLevels"), bAmbientOcclusion ? -1 : 0);
    SetCVar(TEXT("r.MotionBlurQuality"), bMotionBlur ? 4 : 0);
    SetCVar(TEXT("r.SceneColorFringeQuality"), bChromaticAberration ? 1 : 0);
    SetCVar(TEXT("r.DepthOfFieldQuality"), bDepthOfField ? 2 : 0);
    SetCVar(TEXT("r.FilmGrain"), bFilmGrain ? 1 : 0);
    SetCVar(TEXT("r.BloomQuality"), bBloom ? 5 : 0);
    SetCVar(TEXT("r.LensFlareQuality"), bLensFlares ? 2 : 0);
    if (IsRayTracingAvailable())
    {
        SetCVar(TEXT("r.Lumen.HardwareRayTracing"), bRayTracing ? 1 : 0);
    }

    // Audio.
    const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    FAudioDeviceHandle AudioDevice = World ? World->GetAudioDevice() : (GEngine ? GEngine->GetMainAudioDevice() : FAudioDeviceHandle());
    if (AudioDevice.IsValid())
    {
        AudioDevice->SetTransientPrimaryVolume(MasterVolume);

        const UWWNSSettingsConfig* Config = GetDefault<UWWNSSettingsConfig>();
        if (USoundMix* Mix = Config->VolumeMix.LoadSynchronous())
        {
            const TPair<const TSoftObjectPtr<USoundClass>*, float> Classes[] = {
                { &Config->MusicClass, MusicVolume },
                { &Config->SFXClass, SFXVolume },
                { &Config->AmbienceClass, AmbienceVolume },
                { &Config->VoiceClass, VoiceVolume },
            };
            for (const auto& [Class, Volume] : Classes)
            {
                if (USoundClass* SoundClass = Class->LoadSynchronous())
                {
                    AudioDevice->SetSoundMixClassOverride(Mix, SoundClass, Volume, 1.0f, 0.0f, true);
                }
            }
            AudioDevice->PushSoundMixModifier(Mix);
        }
    }
    FApp::SetUnfocusedVolumeMultiplier(bMuteWhenUnfocused ? 0.0f : 1.0f);

    // Interface.
    GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = InterfaceScale;
    if (GEngine)
    {
        GEngine->bSubtitlesEnabled = bSubtitles;
    }
    if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
    {
        static const EColorVisionDeficiency Modes[] = {
            EColorVisionDeficiency::NormalVision,
            EColorVisionDeficiency::Protanope,
            EColorVisionDeficiency::Deuteranope,
            EColorVisionDeficiency::Tritanope,
        };
        const EColorVisionDeficiency Mode = Modes[FMath::Clamp(ColorBlindMode, 0, 3)];
        // Correct (daltonize) rather than simulate, so the game is easier to read.
        FSlateApplication::Get().GetRenderer()->SetColorVisionDeficiencyType(
            Mode, FMath::Clamp(ColorBlindStrength, 1, 10), Mode != EColorVisionDeficiency::NormalVision, false);
    }

    UE_LOG(LogWWNSPlayer, Log, TEXT("Settings applied"));
    OnSettingsApplied.Broadcast();
}

UEnhancedInputUserSettings* UWWNSGameUserSettings::RegisterRebindableContexts(const ULocalPlayer* LocalPlayer)
{
    UEnhancedInputUserSettings* Settings = GetInputUserSettings(LocalPlayer);
    if (!Settings)
    {
        return nullptr;
    }
    for (const TSoftObjectPtr<UInputMappingContext>& Context : GetDefault<UWWNSSettingsConfig>()->RebindableContexts)
    {
        if (const UInputMappingContext* IMC = Context.LoadSynchronous())
        {
            if (!Settings->IsMappingContextRegistered(IMC))
            {
                Settings->RegisterInputMappingContext(IMC);
            }
        }
    }
    return Settings;
}

FKey UWWNSGameUserSettings::GetBoundKey(const ULocalPlayer* LocalPlayer, FName MappingName, const FKey& DefaultKey)
{
    const FPlayerKeyMapping* Mapping = FindMapping(RegisterRebindableContexts(LocalPlayer), MappingName, DefaultKey);
    return Mapping ? Mapping->GetCurrentKey() : DefaultKey;
}

bool UWWNSGameUserSettings::SetBoundKey(const ULocalPlayer* LocalPlayer, FName MappingName, const FKey& DefaultKey, const FKey& NewKey)
{
    UEnhancedInputUserSettings* Settings = RegisterRebindableContexts(LocalPlayer);
    const FPlayerKeyMapping* Mapping = FindMapping(Settings, MappingName, DefaultKey);
    if (!Mapping)
    {
        UE_LOG(LogWWNSPlayer, Warning, TEXT("No rebindable mapping %s (default %s)"), *MappingName.ToString(), *DefaultKey.ToString());
        return false;
    }

    FMapPlayerKeyArgs Args;
    Args.MappingName = MappingName;
    Args.Slot = Mapping->GetSlot();
    Args.NewKey = NewKey;
    FGameplayTagContainer Failure;
    Settings->MapPlayerKey(Args, Failure);
    if (!Failure.IsEmpty())
    {
        UE_LOG(LogWWNSPlayer, Warning, TEXT("Rebinding %s failed: %s"), *MappingName.ToString(), *Failure.ToString());
        return false;
    }
    return true;
}

void UWWNSGameUserSettings::ApplyKeyBindings(const ULocalPlayer* LocalPlayer)
{
    if (UEnhancedInputUserSettings* Settings = GetInputUserSettings(LocalPlayer))
    {
        Settings->ApplySettings();
        Settings->SaveSettings();
    }
}
