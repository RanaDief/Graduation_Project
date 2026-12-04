#include "WWNSSettingsMenuWidget.h"

#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "GeneralProjectSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WWNSGameUserSettings.h"
#include "WWNSLog.h"
#include "WWNSSettingsConfig.h"
#include "WWNSSettingsTabWidget.h"

#define LOCTEXT_NAMESPACE "WWNSSettings"

namespace
{
    enum ETab : int32 { TabGeneral, TabGraphics, TabAudio, TabControls, TabAccessibility, TabCount };

    FText TabName(int32 Tab)
    {
        switch (Tab)
        {
        case TabGeneral:       return LOCTEXT("TabGeneral", "General");
        case TabGraphics:      return LOCTEXT("TabGraphics", "Graphics");
        case TabAudio:         return LOCTEXT("TabAudio", "Audio");
        case TabControls:      return LOCTEXT("TabControls", "Controls");
        default:            return LOCTEXT("TabAccessibility", "Accessibility");
        }
    }

    FText Percent(float V) { return FText::AsPercent(V); }

    int32 NearestIndex(const TArray<float>& Values, float V)
    {
        int32 Best = 0;
        for (int32 i = 1; i < Values.Num(); ++i)
        {
            if (FMath::Abs(Values[i] - V) < FMath::Abs(Values[Best] - V))
            {
                Best = i;
            }
        }
        return Best;
    }
}

// ---------------------------------------------------------------------------
// The list of settings
// ---------------------------------------------------------------------------

void UWWNSSettingsMenuWidget::BuildSettings()
{
    Settings.Reset();
    UWWNSGameUserSettings* S = UWWNSGameUserSettings::Get();
    if (!S)
    {
        UE_LOG(LogWWNSPlayer, Error, TEXT("GameUserSettingsClassName is not WWNSGameUserSettings; settings menu is empty"));
        return;
    }

    const TArray<FText> OffOn = { LOCTEXT("Off", "Off"), LOCTEXT("On", "On") };
    const TArray<FText> Quality = { LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High"),
        LOCTEXT("Epic", "Epic"), LOCTEXT("Cinematic", "Cinematic") };

    auto AddChoice = [this](FName Id, int32 Tab, FText Label, FText Desc, TArray<FText> Options,
        TFunction<float()> Get, TFunction<void(float)> Set, float Default, TFunction<bool()> Enabled = nullptr)
    {
        FWWNSSettingDef& D = Settings.AddDefaulted_GetRef();
        D.Id = Id; D.Tab = Tab; D.Label = Label; D.Description = Desc;
        D.Kind = EWWNSSettingKind::Choice; D.Options = MoveTemp(Options);
        D.Get = MoveTemp(Get); D.Set = MoveTemp(Set); D.Default = Default; D.IsEnabled = MoveTemp(Enabled);
    };
    auto AddToggle = [&](FName Id, int32 Tab, FText Label, FText Desc, bool* Field, bool bDefault,
        TFunction<bool()> Enabled = nullptr)
    {
        AddChoice(Id, Tab, Label, Desc, OffOn,
            [Field] { return *Field ? 1.0f : 0.0f; },
            [Field](float V) { *Field = V > 0.5f; },
            bDefault ? 1.0f : 0.0f, MoveTemp(Enabled));
    };
    auto AddSlider = [this](FName Id, int32 Tab, FText Label, FText Desc, float Min, float Max, float Step,
        TFunction<FText(float)> Format, TFunction<float()> Get, TFunction<void(float)> Set, float Default,
        TFunction<bool()> Enabled = nullptr)
    {
        FWWNSSettingDef& D = Settings.AddDefaulted_GetRef();
        D.Id = Id; D.Tab = Tab; D.Label = Label; D.Description = Desc;
        D.Kind = EWWNSSettingKind::Slider; D.Min = Min; D.Max = Max; D.Step = Step; D.Format = MoveTemp(Format);
        D.Get = MoveTemp(Get); D.Set = MoveTemp(Set); D.Default = Default; D.IsEnabled = MoveTemp(Enabled);
    };
    auto AddFloat = [&](FName Id, int32 Tab, FText Label, FText Desc, float Min, float Max, float Step,
        TFunction<FText(float)> Format, float* Field, float Default, TFunction<bool()> Enabled = nullptr)
    {
        AddSlider(Id, Tab, Label, Desc, Min, Max, Step, MoveTemp(Format),
            [Field] { return *Field; }, [Field](float V) { *Field = V; }, Default, MoveTemp(Enabled));
    };
    auto AddQuality = [&](FName Id, FText Label, FText Desc, TFunction<int32()> Get, TFunction<void(int32)> Set)
    {
        AddChoice(Id, TabGraphics, Label, Desc, Quality,
            [Get] { return float(FMath::Clamp(Get(), 0, 4)); },
            [Set](float V) { Set(FMath::RoundToInt(V)); }, 3.0f);
    };

    // --- General ----------------------------------------------------------------

    AddChoice("WindowMode", TabGeneral, LOCTEXT("WindowMode", "Window Mode"),
        LOCTEXT("WindowModeDesc", "Fullscreen, a borderless window covering the screen, or a normal window."),
        { LOCTEXT("Fullscreen", "Fullscreen"), LOCTEXT("Borderless", "Borderless"), LOCTEXT("Windowed", "Windowed") },
        [S] { return float(S->GetFullscreenMode()); },
        [S](float V) { S->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(FMath::RoundToInt(V))); },
        1.0f);

    Resolutions.Reset();
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
    if (Resolutions.IsEmpty())
    {
        UKismetSystemLibrary::GetConvenientWindowedResolutions(Resolutions);
    }
    Resolutions.AddUnique(S->GetScreenResolution());
    Resolutions.AddUnique(S->GetDesktopResolution());
    Resolutions.RemoveAll([](const FIntPoint& R) { return R.X <= 0 || R.Y <= 0; });
    Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
    TArray<FText> ResolutionNames;
    for (const FIntPoint& R : Resolutions)
    {
        ResolutionNames.Add(FText::Format(LOCTEXT("ResolutionFmt", "{0} × {1}"), FText::AsNumber(R.X, &FNumberFormattingOptions::DefaultNoGrouping()), FText::AsNumber(R.Y, &FNumberFormattingOptions::DefaultNoGrouping())));
    }
    AddChoice("Resolution", TabGeneral, LOCTEXT("Resolution", "Resolution"),
        LOCTEXT("ResolutionDesc", "Screen resolution. Borderless mode always uses the desktop resolution."),
        ResolutionNames,
        [this, S] { return float(FMath::Max(0, Resolutions.IndexOfByKey(S->GetScreenResolution()))); },
        [this, S](float V) { S->SetScreenResolution(Resolutions[FMath::Clamp(FMath::RoundToInt(V), 0, Resolutions.Num() - 1)]); },
        float(FMath::Max(0, Resolutions.IndexOfByKey(S->GetDesktopResolution()))),
        [S] { return S->GetFullscreenMode() != EWindowMode::WindowedFullscreen; });

    AddChoice("VSync", TabGeneral, LOCTEXT("VSync", "V-Sync"),
        LOCTEXT("VSyncDesc", "Matches the frame rate to the display to stop tearing. Can add a little input delay."),
        OffOn, [S] { return S->IsVSyncEnabled() ? 1.0f : 0.0f; }, [S](float V) { S->SetVSyncEnabled(V > 0.5f); }, 1.0f);

    static const TArray<float> FrameRates = { 30, 60, 90, 120, 144, 165, 240, 0 };
    AddChoice("FrameRateLimit", TabGeneral, LOCTEXT("FrameRateLimit", "Frame Rate Limit"),
        LOCTEXT("FrameRateLimitDesc", "Caps the frame rate to save power and heat."),
        { FText::AsNumber(30), FText::AsNumber(60), FText::AsNumber(90), FText::AsNumber(120), FText::AsNumber(144),
          FText::AsNumber(165), FText::AsNumber(240), LOCTEXT("Unlimited", "Unlimited") },
        [S] { return float(NearestIndex(FrameRates, S->GetFrameRateLimit())); },
        [S](float V) { S->SetFrameRateLimit(FrameRates[FMath::Clamp(FMath::RoundToInt(V), 0, FrameRates.Num() - 1)]); },
        7.0f);

    AddFloat("FieldOfView", TabGeneral, LOCTEXT("FieldOfView", "Field of View"),
        LOCTEXT("FieldOfViewDesc", "How wide the camera sees. Wider can help with motion sickness."),
        70.0f, 110.0f, 1.0f, [](float V) { return FText::Format(LOCTEXT("Degrees", "{0}°"), FText::AsNumber(FMath::RoundToInt(V))); },
        &S->FieldOfView, 90.0f);

    AddFloat("Brightness", TabGeneral, LOCTEXT("Brightness", "Brightness"),
        LOCTEXT("BrightnessDesc", "Overall image brightness. Raise it if dark rooms are hard to read."),
        0.0f, 1.0f, 0.05f, Percent, &S->Brightness, 0.5f);

    AddToggle("ShowReticle", TabGeneral, LOCTEXT("ShowReticle", "Reticle"),
        LOCTEXT("ShowReticleDesc", "The small dot in the centre of the screen."), &S->bShowReticle, true);
    AddToggle("InteractionPrompts", TabGeneral, LOCTEXT("InteractionPrompts", "Interaction Prompts"),
        LOCTEXT("InteractionPromptsDesc", "Shows what pressing Interact will do, e.g. \"E  Inspect\"."),
        &S->bShowInteractionPrompts, true);
    AddToggle("InspectionHints", TabGeneral, LOCTEXT("InspectionHints", "Inspection Controls Hint"),
        LOCTEXT("InspectionHintsDesc", "Shows how to turn, zoom and put back an object while inspecting it."),
        &S->bShowInspectionHints, true);

    // --- Graphics -----------------------------------------------------------------

    AddChoice("GraphicsPreset", TabGraphics, LOCTEXT("GraphicsPreset", "Graphics Preset"),
        LOCTEXT("GraphicsPresetDesc", "Sets every quality option below at once. Changing one of them shows Custom."),
        { LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High"), LOCTEXT("Epic", "Epic"),
          LOCTEXT("Cinematic", "Cinematic"), LOCTEXT("Custom", "Custom") },
        [S] { const int32 L = S->GetOverallScalabilityLevel(); return float(L < 0 ? 5 : L); },
        [S](float V) { const int32 L = FMath::RoundToInt(V); if (L >= 0 && L <= 4) { S->SetOverallScalabilityLevel(L); } },
        3.0f);

    AddSlider("ResolutionScale", TabGraphics, LOCTEXT("ResolutionScale", "Resolution Scale"),
        LOCTEXT("ResolutionScaleDesc", "Renders fewer pixels and scales up. Lower is faster but softer."),
        50.0f, 100.0f, 5.0f,
        [](float V) { return FText::Format(LOCTEXT("PercentInt", "{0}%"), FText::AsNumber(FMath::RoundToInt(V))); },
        [S] { float N, Value, Min, Max; S->GetResolutionScaleInformationEx(N, Value, Min, Max); return Value; },
        [S](float V) { S->SetResolutionScaleValueEx(V); }, 100.0f);

    static const TArray<float> AAMethods = { 0, 1, 2, 4 };
    AddChoice("AntiAliasing", TabGraphics, LOCTEXT("AntiAliasing", "Anti-Aliasing"),
        LOCTEXT("AntiAliasingDesc", "Smooths jagged edges. TSR looks best; FXAA is the cheapest."),
        { LOCTEXT("Off", "Off"), LOCTEXT("FXAA", "FXAA"), LOCTEXT("TAA", "TAA"), LOCTEXT("TSR", "TSR") },
        [S] { return float(NearestIndex(AAMethods, float(S->AntiAliasingMethod))); },
        [S](float V) { S->AntiAliasingMethod = int32(AAMethods[FMath::Clamp(FMath::RoundToInt(V), 0, 3)]); },
        3.0f);

    AddQuality("TextureQuality", LOCTEXT("TextureQuality", "Texture Quality"),
        LOCTEXT("TextureQualityDesc", "Texture detail. Lower it if the game stutters on a GPU with little memory."),
        [S] { return S->GetTextureQuality(); }, [S](int32 V) { S->SetTextureQuality(V); });
    AddQuality("ShadowQuality", LOCTEXT("ShadowQuality", "Shadow Quality"),
        LOCTEXT("ShadowQualityDesc", "Shadow sharpness and range."),
        [S] { return S->GetShadowQuality(); }, [S](int32 V) { S->SetShadowQuality(V); });
    AddQuality("GlobalIllumination", LOCTEXT("GlobalIllumination", "Global Illumination"),
        LOCTEXT("GlobalIlluminationDesc", "How light bounces around rooms."),
        [S] { return S->GetGlobalIlluminationQuality(); }, [S](int32 V) { S->SetGlobalIlluminationQuality(V); });
    AddQuality("Reflections", LOCTEXT("Reflections", "Reflections"),
        LOCTEXT("ReflectionsDesc", "Quality of reflections on glass, floors and metal."),
        [S] { return S->GetReflectionQuality(); }, [S](int32 V) { S->SetReflectionQuality(V); });
    AddQuality("ViewDistance", LOCTEXT("ViewDistance", "View Distance"),
        LOCTEXT("ViewDistanceDesc", "How far away detail is kept."),
        [S] { return S->GetViewDistanceQuality(); }, [S](int32 V) { S->SetViewDistanceQuality(V); });
    AddQuality("PostProcessing", LOCTEXT("PostProcessing", "Post-Processing"),
        LOCTEXT("PostProcessingDesc", "Quality of screen effects such as bloom and depth of field."),
        [S] { return S->GetPostProcessingQuality(); }, [S](int32 V) { S->SetPostProcessingQuality(V); });
    AddQuality("VFXQuality", LOCTEXT("VFXQuality", "VFX Quality"),
        LOCTEXT("VFXQualityDesc", "Detail of particles and visual effects, including memory echoes."),
        [S] { return S->GetVisualEffectQuality(); }, [S](int32 V) { S->SetVisualEffectQuality(V); });
    AddQuality("Foliage", LOCTEXT("Foliage", "Foliage"),
        LOCTEXT("FoliageDesc", "Amount and detail of plants."),
        [S] { return S->GetFoliageQuality(); }, [S](int32 V) { S->SetFoliageQuality(V); });
    AddQuality("Shading", LOCTEXT("Shading", "Shading"),
        LOCTEXT("ShadingDesc", "Detail of material and surface lighting."),
        [S] { return S->GetShadingQuality(); }, [S](int32 V) { S->SetShadingQuality(V); });

    AddToggle("AmbientOcclusion", TabGraphics, LOCTEXT("AmbientOcclusion", "Ambient Occlusion"),
        LOCTEXT("AmbientOcclusionDesc", "Soft contact shadows in corners and under objects."), &S->bAmbientOcclusion, true);
    AddToggle("MotionBlur", TabGraphics, LOCTEXT("MotionBlur", "Motion Blur"),
        LOCTEXT("MotionBlurDesc", "Blurs fast camera movement. Off can help with motion sickness."), &S->bMotionBlur, false);
    AddToggle("ChromaticAberration", TabGraphics, LOCTEXT("ChromaticAberration", "Chromatic Aberration"),
        LOCTEXT("ChromaticAberrationDesc", "Colour fringing towards the edges of the screen."), &S->bChromaticAberration, true);
    AddToggle("DepthOfField", TabGraphics, LOCTEXT("DepthOfField", "Depth of Field"),
        LOCTEXT("DepthOfFieldDesc", "Blurs what is out of focus."), &S->bDepthOfField, true);
    AddToggle("FilmGrain", TabGraphics, LOCTEXT("FilmGrain", "Film Grain"),
        LOCTEXT("FilmGrainDesc", "A light noise over the image."), &S->bFilmGrain, true);
    AddToggle("Bloom", TabGraphics, LOCTEXT("Bloom", "Bloom"),
        LOCTEXT("BloomDesc", "Glow around bright lights."), &S->bBloom, true);
    AddToggle("LensFlares", TabGraphics, LOCTEXT("LensFlares", "Lens Flares"),
        LOCTEXT("LensFlaresDesc", "Streaks and rings from bright lights."), &S->bLensFlares, true);
    AddToggle("RayTracing", TabGraphics, LOCTEXT("RayTracing", "Ray Tracing"),
        LOCTEXT("RayTracingDesc", "Hardware ray-traced lighting. Needs a GPU that supports it."), &S->bRayTracing, false,
        [] { return UWWNSGameUserSettings::IsRayTracingAvailable(); });

    // --- Audio ----------------------------------------------------------------------

    AddFloat("MasterVolume", TabAudio, LOCTEXT("MasterVolume", "Master Volume"),
        LOCTEXT("MasterVolumeDesc", "Volume of everything."), 0.0f, 1.0f, 0.05f, Percent, &S->MasterVolume, 1.0f);
    AddFloat("MusicVolume", TabAudio, LOCTEXT("MusicVolume", "Music"),
        LOCTEXT("MusicVolumeDesc", "Volume of the score."), 0.0f, 1.0f, 0.05f, Percent, &S->MusicVolume, 1.0f);
    AddFloat("SFXVolume", TabAudio, LOCTEXT("SFXVolume", "Sound Effects"),
        LOCTEXT("SFXVolumeDesc", "Volume of objects, footsteps and interactions."), 0.0f, 1.0f, 0.05f, Percent, &S->SFXVolume, 1.0f);
    AddFloat("AmbienceVolume", TabAudio, LOCTEXT("AmbienceVolume", "Ambience"),
        LOCTEXT("AmbienceVolumeDesc", "Volume of room tone, rain and background sound."), 0.0f, 1.0f, 0.05f, Percent, &S->AmbienceVolume, 1.0f);
    AddFloat("VoiceVolume", TabAudio, LOCTEXT("VoiceVolume", "Dialogue"),
        LOCTEXT("VoiceVolumeDesc", "Volume of voices in memories."), 0.0f, 1.0f, 0.05f, Percent, &S->VoiceVolume, 1.0f);
    AddToggle("MuteWhenUnfocused", TabAudio, LOCTEXT("MuteWhenUnfocused", "Mute in Background"),
        LOCTEXT("MuteWhenUnfocusedDesc", "Silences the game while another window is active."), &S->bMuteWhenUnfocused, true);

    // --- Controls -------------------------------------------------------------------

    AddFloat("MouseSensitivity", TabControls, LOCTEXT("MouseSensitivity", "Mouse Sensitivity"),
        LOCTEXT("MouseSensitivityDesc", "How fast the camera turns with the mouse."), 0.1f, 3.0f, 0.05f,
        [](float V) { FNumberFormattingOptions O; O.MinimumFractionalDigits = 2; O.MaximumFractionalDigits = 2; return FText::Format(LOCTEXT("Multiplier", "{0}×"), FText::AsNumber(V, &O)); },
        &S->MouseSensitivity, 1.0f);
    AddToggle("InvertLookY", TabControls, LOCTEXT("InvertLookY", "Invert Vertical Look"),
        LOCTEXT("InvertLookYDesc", "Moving the mouse up looks down."), &S->bInvertLookY, false);
    AddToggle("InvertLookX", TabControls, LOCTEXT("InvertLookX", "Invert Horizontal Look"),
        LOCTEXT("InvertLookXDesc", "Moving the mouse right looks left."), &S->bInvertLookX, false);

    const TArray<FWWNSKeyBindingEntry>& Keys = GetDefault<UWWNSSettingsConfig>()->KeyBindings;
    for (int32 k = 0; k < Keys.Num(); ++k)
    {
        FWWNSSettingDef& D = Settings.AddDefaulted_GetRef();
        D.Id = FName(*FString::Printf(TEXT("Key_%s_%s"), *Keys[k].MappingName.ToString(), *Keys[k].DefaultKey.ToString()));
        D.Tab = TabControls;
        D.Label = Keys[k].DisplayName;
        D.Description = LOCTEXT("KeyDesc", "Select and press Enter (or click), then press the new key. Escape cancels.");
        D.Kind = EWWNSSettingKind::Key;
        D.KeyIndex = k;
    }

    // --- Accessibility --------------------------------------------------------------

    AddToggle("Subtitles", TabAccessibility, LOCTEXT("Subtitles", "Subtitles"),
        LOCTEXT("SubtitlesDesc", "Shows spoken lines as text."), &S->bSubtitles, true);
    AddChoice("SubtitleSize", TabAccessibility, LOCTEXT("SubtitleSize", "Subtitle Size"),
        LOCTEXT("SubtitleSizeDesc", "Size of subtitle text."),
        { LOCTEXT("Small", "Small"), LOCTEXT("MediumSize", "Medium"), LOCTEXT("Large", "Large"), LOCTEXT("ExtraLarge", "Extra Large") },
        [S] { return float(S->SubtitleSize); }, [S](float V) { S->SubtitleSize = FMath::RoundToInt(V); }, 1.0f,
        [S] { return S->bSubtitles; });
    AddChoice("SubtitleBackground", TabAccessibility, LOCTEXT("SubtitleBackground", "Subtitle Background"),
        LOCTEXT("SubtitleBackgroundDesc", "A backing behind subtitles to make them easier to read."),
        { LOCTEXT("None", "None"), LOCTEXT("Dim", "Dim"), LOCTEXT("Solid", "Solid") },
        [S] { return float(S->SubtitleBackground); }, [S](float V) { S->SubtitleBackground = FMath::RoundToInt(V); }, 1.0f,
        [S] { return S->bSubtitles; });
    AddFloat("InterfaceScale", TabAccessibility, LOCTEXT("InterfaceScale", "Interface Scale"),
        LOCTEXT("InterfaceScaleDesc", "Size of menus and on-screen text."), 0.8f, 1.5f, 0.05f, Percent, &S->InterfaceScale, 1.0f);
    AddChoice("ColorBlindMode", TabAccessibility, LOCTEXT("ColorBlindMode", "Colour-Blind Mode"),
        LOCTEXT("ColorBlindModeDesc", "Adjusts colours across the whole screen for the chosen type of colour blindness."),
        { LOCTEXT("Off", "Off"), LOCTEXT("Protanopia", "Protanopia"), LOCTEXT("Deuteranopia", "Deuteranopia"), LOCTEXT("Tritanopia", "Tritanopia") },
        [S] { return float(S->ColorBlindMode); }, [S](float V) { S->ColorBlindMode = FMath::RoundToInt(V); }, 0.0f);
    AddSlider("ColorBlindStrength", TabAccessibility, LOCTEXT("ColorBlindStrength", "Colour-Blind Strength"),
        LOCTEXT("ColorBlindStrengthDesc", "How strongly colours are adjusted."), 1.0f, 10.0f, 1.0f,
        [](float V) { return FText::AsNumber(FMath::RoundToInt(V)); },
        [S] { return float(S->ColorBlindStrength); }, [S](float V) { S->ColorBlindStrength = FMath::RoundToInt(V); }, 10.0f,
        [S] { return S->ColorBlindMode > 0; });
    AddFloat("CameraShake", TabAccessibility, LOCTEXT("CameraShake", "Camera Shake"),
        LOCTEXT("CameraShakeDesc", "Strength of camera shakes."), 0.0f, 1.0f, 0.05f, Percent, &S->CameraShakeScale, 1.0f);
    AddFloat("DistortionIntensity", TabAccessibility, LOCTEXT("DistortionIntensity", "Distortion Effects"),
        LOCTEXT("DistortionIntensityDesc", "Strength of the visual distortion when emotional pressure rises."),
        0.0f, 1.0f, 0.05f, Percent, &S->DistortionIntensity, 1.0f);
    AddToggle("ReduceFlashing", TabAccessibility, LOCTEXT("ReduceFlashing", "Reduce Flashing"),
        LOCTEXT("ReduceFlashingDesc", "Softens sudden flashes and bright transitions."), &S->bReduceFlashing, false);
}

// ---------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------

const ULocalPlayer* UWWNSSettingsMenuWidget::GetPlayer() const
{
    return GetOwningLocalPlayer();
}

float UWWNSSettingsMenuWidget::ReadValue(int32 i) const
{
    const FWWNSSettingDef& D = Settings[i];
    return D.Get ? D.Get() : 0.0f;
}

void UWWNSSettingsMenuWidget::WriteValue(int32 i, float Value)
{
    const FWWNSSettingDef& D = Settings[i];
    if (!D.Set)
    {
        return;
    }
    if (D.Kind == EWWNSSettingKind::Slider)
    {
        Value = FMath::Clamp(FMath::GridSnap(Value - D.Min, D.Step) + D.Min, D.Min, D.Max);
    }
    D.Set(Value);
}

FText UWWNSSettingsMenuWidget::FormatValue(int32 i) const
{
    const FWWNSSettingDef& D = Settings[i];
    switch (D.Kind)
    {
    case EWWNSSettingKind::Key:
        return PendingKeys.IsValidIndex(D.KeyIndex) ? PendingKeys[D.KeyIndex].GetDisplayName() : FText::GetEmpty();
    case EWWNSSettingKind::Slider:
        return D.Format ? D.Format(ReadValue(i)) : FText::AsNumber(ReadValue(i));
    default:
    {
        const int32 Option = FMath::RoundToInt(ReadValue(i));
        return D.Options.IsValidIndex(Option) ? D.Options[Option] : FText::GetEmpty();
    }
    }
}

bool UWWNSSettingsMenuWidget::IsSettingEnabled(int32 i) const
{
    return !Settings[i].IsEnabled || Settings[i].IsEnabled();
}

void UWWNSSettingsMenuWidget::SnapshotValues()
{
    OriginalValues.SetNum(Settings.Num());
    for (int32 i = 0; i < Settings.Num(); ++i)
    {
        OriginalValues[i] = ReadValue(i);
    }

    const TArray<FWWNSKeyBindingEntry>& Keys = GetDefault<UWWNSSettingsConfig>()->KeyBindings;
    AppliedKeys.SetNum(Keys.Num());
    for (int32 k = 0; k < Keys.Num(); ++k)
    {
        AppliedKeys[k] = UWWNSGameUserSettings::GetBoundKey(GetPlayer(), Keys[k].MappingName, Keys[k].DefaultKey);
    }
    PendingKeys = AppliedKeys;
}

bool UWWNSSettingsMenuWidget::HasPendingChanges() const
{
    for (int32 i = 0; i < Settings.Num(); ++i)
    {
        if (Settings[i].Get && OriginalValues.IsValidIndex(i) && !FMath::IsNearlyEqual(ReadValue(i), OriginalValues[i], 0.001f))
        {
            return true;
        }
    }
    return PendingKeys != AppliedKeys;
}

void UWWNSSettingsMenuWidget::DiscardChanges()
{
    // In list order: the graphics preset comes before the groups it sets.
    for (int32 i = 0; i < Settings.Num(); ++i)
    {
        if (OriginalValues.IsValidIndex(i))
        {
            WriteValue(i, OriginalValues[i]);
        }
    }
    PendingKeys = AppliedKeys;
    RefreshRows();
}

// ---------------------------------------------------------------------------
// Lifetime and layout
// ---------------------------------------------------------------------------

void UWWNSSettingsMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    SetIsFocusable(true);
    ApplyButton->OnClicked.AddDynamic(this, &UWWNSSettingsMenuWidget::HandleApplyClicked);
    RestoreDefaultsButton->OnClicked.AddDynamic(this, &UWWNSSettingsMenuWidget::HandleRestoreClicked);
    BackButton->OnClicked.AddDynamic(this, &UWWNSSettingsMenuWidget::HandleBackClicked);
    if (ConfirmApplyButton)   { ConfirmApplyButton->OnClicked.AddDynamic(this, &UWWNSSettingsMenuWidget::HandleConfirmApply); }
    if (ConfirmDiscardButton) { ConfirmDiscardButton->OnClicked.AddDynamic(this, &UWWNSSettingsMenuWidget::HandleConfirmDiscard); }
    if (ConfirmCancelButton)  { ConfirmCancelButton->OnClicked.AddDynamic(this, &UWWNSSettingsMenuWidget::HandleConfirmCancel); }

    if (VersionText)
    {
        VersionText->SetText(FText::Format(LOCTEXT("Version", "Version {0}"),
            FText::FromString(GetDefault<UGeneralProjectSettings>()->ProjectVersion)));
    }
}

void UWWNSSettingsMenuWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    // Show real tabs and rows in the widget designer, so the row and tab
    // Blueprints can be restyled in place.
    if (IsDesignTime())
    {
        BuildSettings();
        SnapshotValues();
        BuildTabs();
        ShowConfirm(false);
        SelectTab(0);
    }
}

void UWWNSSettingsMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UWWNSGameUserSettings::RegisterRebindableContexts(GetPlayer());
    BuildSettings();
    SnapshotValues();
    BuildTabs();
    ShowConfirm(false);
    SelectTab(0);
}

void UWWNSSettingsMenuWidget::NativeDestruct()
{
    Super::NativeDestruct();
}

void UWWNSSettingsMenuWidget::BuildTabs()
{
    TabList->ClearChildren();
    Tabs.Reset();
    if (!TabClass)
    {
        return;
    }
    for (int32 t = 0; t < TabCount; ++t)
    {
        UWWNSSettingsTabWidget* Tab = CreateWidget<UWWNSSettingsTabWidget>(this, TabClass);
        if (!Tab || !Tab->IsComplete())
        {
            continue;
        }
        Tab->Setup(this, t, TabName(t), TabIcons.IsValidIndex(t) ? TabIcons[t].Get() : nullptr);
        TabList->AddChild(Tab);
        Tabs.Add(Tab);
    }
}

void UWWNSSettingsMenuWidget::SelectTab(int32 TabIndex)
{
    CurrentTab = (TabIndex % TabCount + TabCount) % TabCount;
    for (int32 t = 0; t < Tabs.Num(); ++t)
    {
        Tabs[t]->SetSelected(t == CurrentTab);
    }
    RebuildRows();
}

void UWWNSSettingsMenuWidget::RebuildRows()
{
    RowList->ClearChildren();
    Rows.Reset();
    RowSettings.Reset();
    if (!RowClass)
    {
        return;
    }
    for (int32 i = 0; i < Settings.Num(); ++i)
    {
        const FWWNSSettingDef& D = Settings[i];
        if (D.Tab != CurrentTab)
        {
            continue;
        }
        UWWNSSettingRowWidget* Row = CreateWidget<UWWNSSettingRowWidget>(this, RowClass);
        if (!Row || !Row->IsComplete())
        {
            continue;
        }
        Row->Setup(this, Rows.Num(), D.Kind, D.Label, D.Min, D.Max, D.Step);
        RowList->AddChild(Row);
        Rows.Add(Row);
        RowSettings.Add(i);
    }
    if (RowScroll)
    {
        RowScroll->ScrollToStart();
    }
    SelectedRow = INDEX_NONE;
    RefreshRows();
    SelectRow(0);
}

void UWWNSSettingsMenuWidget::RefreshRows()
{
    for (int32 r = 0; r < Rows.Num(); ++r)
    {
        const int32 i = RowSettings[r];
        Rows[r]->Refresh(FormatValue(i), ReadValue(i), IsSettingEnabled(i));
    }
    RefreshButtons();
}

void UWWNSSettingsMenuWidget::RefreshButtons()
{
    ApplyButton->SetIsEnabled(HasPendingChanges());
}

void UWWNSSettingsMenuWidget::SelectRow(int32 RowIndex)
{
    if (!Rows.IsValidIndex(RowIndex) || bConfirmOpen)
    {
        return;
    }
    if (RowIndex != SelectedRow)
    {
        if (Rows.IsValidIndex(SelectedRow))
        {
            Rows[SelectedRow]->SetSelected(false);
        }
        SelectedRow = RowIndex;
        Rows[SelectedRow]->SetSelected(true);
        if (RowScroll)
        {
            RowScroll->ScrollWidgetIntoView(Rows[SelectedRow], true, EDescendantScrollDestination::IntoView);
        }
        if (DescriptionText)
        {
            DescriptionText->SetText(Settings[RowSettings[SelectedRow]].Description);
        }
    }
    if (!IsDesignTime() && !Rows[SelectedRow]->HasKeyboardFocus())
    {
        Rows[SelectedRow]->SetKeyboardFocus();
    }
}

// ---------------------------------------------------------------------------
// Editing
// ---------------------------------------------------------------------------

void UWWNSSettingsMenuWidget::StepValue(int32 RowIndex, int32 Direction)
{
    if (!Rows.IsValidIndex(RowIndex))
    {
        return;
    }
    const int32 i = RowSettings[RowIndex];
    const FWWNSSettingDef& D = Settings[i];
    if (Direction != 0 && IsSettingEnabled(i))
    {
        if (D.Kind == EWWNSSettingKind::Choice)
        {
            // "Custom" (the preset's last option) is only shown, never chosen.
            const int32 Count = D.Id == FName("GraphicsPreset") ? D.Options.Num() - 1 : D.Options.Num();
            const int32 Current = FMath::Clamp(FMath::RoundToInt(ReadValue(i)), 0, Count - 1);
            WriteValue(i, float((Current + Direction + Count) % Count));
        }
        else if (D.Kind == EWWNSSettingKind::Slider)
        {
            WriteValue(i, ReadValue(i) + Direction * D.Step);
        }
    }
    RefreshRows();
}

void UWWNSSettingsMenuWidget::SetSliderValue(int32 RowIndex, float Value)
{
    if (Rows.IsValidIndex(RowIndex) && IsSettingEnabled(RowSettings[RowIndex]))
    {
        WriteValue(RowSettings[RowIndex], Value);
        RefreshRows();
    }
}

void UWWNSSettingsMenuWidget::SetCapturedKey(int32 RowIndex, const FKey& Key)
{
    if (!Rows.IsValidIndex(RowIndex))
    {
        return;
    }
    const int32 k = Settings[RowSettings[RowIndex]].KeyIndex;
    if (PendingKeys.IsValidIndex(k) && Key.IsValid())
    {
        // A key does one thing per group: whatever had it takes this entry's old key.
        const TArray<FWWNSKeyBindingEntry>& Keys = GetDefault<UWWNSSettingsConfig>()->KeyBindings;
        for (int32 Other = 0; Other < PendingKeys.Num(); ++Other)
        {
            if (Other != k && PendingKeys[Other] == Key && Keys[Other].Group == Keys[k].Group)
            {
                PendingKeys[Other] = PendingKeys[k];
            }
        }
        PendingKeys[k] = Key;
    }
    RefreshRows();
}

void UWWNSSettingsMenuWidget::ApplyChanges()
{
    UWWNSGameUserSettings* S = UWWNSGameUserSettings::Get();
    if (!S)
    {
        return;
    }

    S->ApplySettings(false);
    S->ConfirmVideoMode();
    S->ApplyCustomSettings(this); // also for this world's audio device (PIE)
    S->SaveSettings();

    const TArray<FWWNSKeyBindingEntry>& Keys = GetDefault<UWWNSSettingsConfig>()->KeyBindings;
    bool bKeysChanged = false;
    for (int32 k = 0; k < Keys.Num() && k < PendingKeys.Num(); ++k)
    {
        if (PendingKeys[k] != AppliedKeys[k])
        {
            bKeysChanged |= UWWNSGameUserSettings::SetBoundKey(GetPlayer(), Keys[k].MappingName, Keys[k].DefaultKey, PendingKeys[k]);
        }
    }
    if (bKeysChanged)
    {
        UWWNSGameUserSettings::ApplyKeyBindings(GetPlayer());
    }

    SnapshotValues();
    RefreshRows();
    UE_LOG(LogWWNSPlayer, Log, TEXT("Settings saved"));
}

void UWWNSSettingsMenuWidget::RestoreDefaults()
{
    const TArray<FWWNSKeyBindingEntry>& Keys = GetDefault<UWWNSSettingsConfig>()->KeyBindings;
    for (int32 i = 0; i < Settings.Num(); ++i)
    {
        const FWWNSSettingDef& D = Settings[i];
        if (D.Tab != CurrentTab)
        {
            continue;
        }
        if (D.Kind == EWWNSSettingKind::Key)
        {
            if (Keys.IsValidIndex(D.KeyIndex) && PendingKeys.IsValidIndex(D.KeyIndex))
            {
                PendingKeys[D.KeyIndex] = Keys[D.KeyIndex].DefaultKey;
            }
        }
        else
        {
            WriteValue(i, D.Default);
        }
    }
    RefreshRows();
}

// ---------------------------------------------------------------------------
// Leaving
// ---------------------------------------------------------------------------

void UWWNSSettingsMenuWidget::RequestBack()
{
    if (HasPendingChanges() && ConfirmPanel)
    {
        ShowConfirm(true);
        return;
    }
    DiscardChanges();
    Close();
}

void UWWNSSettingsMenuWidget::ShowConfirm(bool bShow)
{
    bConfirmOpen = bShow && ConfirmPanel;
    if (ConfirmPanel)
    {
        ConfirmPanel->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    if (IsDesignTime())
    {
        return;
    }
    if (bShow)
    {
        SetKeyboardFocus();
    }
    else if (Rows.IsValidIndex(SelectedRow))
    {
        Rows[SelectedRow]->SetKeyboardFocus();
    }
}

void UWWNSSettingsMenuWidget::Close()
{
    ShowConfirm(false);
    OnClosed.Broadcast();
    RemoveFromParent();
}

void UWWNSSettingsMenuWidget::HandleApplyClicked()    { ApplyChanges(); }
void UWWNSSettingsMenuWidget::HandleRestoreClicked()  { RestoreDefaults(); }
void UWWNSSettingsMenuWidget::HandleBackClicked()     { RequestBack(); }
void UWWNSSettingsMenuWidget::HandleConfirmApply()    { ApplyChanges(); Close(); }
void UWWNSSettingsMenuWidget::HandleConfirmDiscard()  { DiscardChanges(); Close(); }
void UWWNSSettingsMenuWidget::HandleConfirmCancel()   { ShowConfirm(false); }

FReply UWWNSSettingsMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    UE_LOG(LogWWNSPlayer, Verbose, TEXT("Settings menu key %s (row %d)"), *Key.ToString(), SelectedRow);

    if (bConfirmOpen)
    {
        if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right) { HandleConfirmCancel(); }
        else if (Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) { HandleConfirmApply(); }
        return FReply::Handled();
    }

    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        RequestBack();
        return FReply::Handled();
    }
    if (Key == EKeys::Q || Key == EKeys::Gamepad_LeftShoulder)
    {
        SelectTab(CurrentTab - 1);
        return FReply::Handled();
    }
    if (Key == EKeys::E || Key == EKeys::Gamepad_RightShoulder)
    {
        SelectTab(CurrentTab + 1);
        return FReply::Handled();
    }
    const bool bUp = Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up;
    const bool bDown = Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down;
    if ((bUp || bDown) && Rows.Num() > 0)
    {
        SelectRow(FMath::Clamp(SelectedRow + (bUp ? -1 : 1), 0, Rows.Num() - 1));
        return FReply::Handled();
    }
    if (Key == EKeys::F || Key == EKeys::Gamepad_FaceButton_Left)
    {
        ApplyChanges();
        return FReply::Handled();
    }
    if (Key == EKeys::R || Key == EKeys::Gamepad_FaceButton_Top)
    {
        RestoreDefaults();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

// ---------------------------------------------------------------------------
// Test helpers
// ---------------------------------------------------------------------------

TArray<FName> UWWNSSettingsMenuWidget::GetSettingIds() const
{
    TArray<FName> Ids;
    for (const FWWNSSettingDef& D : Settings) { Ids.Add(D.Id); }
    return Ids;
}

float UWWNSSettingsMenuWidget::GetSettingValue(FName Id) const
{
    const int32 i = Settings.IndexOfByPredicate([Id](const FWWNSSettingDef& D) { return D.Id == Id; });
    return i == INDEX_NONE ? 0.0f : ReadValue(i);
}

void UWWNSSettingsMenuWidget::SetSettingValue(FName Id, float Value)
{
    const int32 i = Settings.IndexOfByPredicate([Id](const FWWNSSettingDef& D) { return D.Id == Id; });
    if (i != INDEX_NONE)
    {
        WriteValue(i, Value);
        RefreshRows();
    }
}

#undef LOCTEXT_NAMESPACE
