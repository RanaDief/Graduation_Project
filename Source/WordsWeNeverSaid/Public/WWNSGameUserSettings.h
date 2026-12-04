#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "WWNSGameUserSettings.generated.h"

class ULocalPlayer;
class UEnhancedInputUserSettings;

DECLARE_MULTICAST_DELEGATE(FOnWWNSSettingsApplied);

/**
 * The player's settings, saved in GameUserSettings.ini. Extends the engine's
 * video/scalability settings with the game's own: display, post-processing,
 * audio, controls and accessibility. Docs/UI/Settings-Screen.md.
 *
 * Fields are only changed here; nothing takes effect until ApplySettings()
 * (or ApplyCustomSettings() for the custom ones) runs.
 *
 * Some accessibility values are stored for systems that do not exist yet
 * (subtitle display, camera shake, distortion); they read them from here.
 */
UCLASS(Config = GameUserSettings, ConfigDoNotCheckDefaults)
class WORDSWENEVERSAID_API UWWNSGameUserSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:

    UWWNSGameUserSettings();

    /** The game's settings object. Never null in a correctly configured project. */
    static UWWNSGameUserSettings* Get();

    /** The player's settings, for Blueprints (subtitles, camera shakes and so on). */
    UFUNCTION(BlueprintPure, Category = "Settings", meta = (DisplayName = "Get WWNS Game User Settings"))
    static UWWNSGameUserSettings* GetWWNSGameUserSettings() { return Get(); }

    // --- General --------------------------------------------------------------

    /** Horizontal field of view, degrees. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|General") float FieldOfView;
    /** 0..1, 0.5 is neutral. Mapped to display gamma 1.7..2.7. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|General") float Brightness;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|General") bool bShowReticle;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|General") bool bShowInteractionPrompts;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|General") bool bShowInspectionHints;

    // --- Graphics (on top of the engine's scalability groups) -----------------

    /** r.AntiAliasingMethod: 0 off, 1 FXAA, 2 TAA, 4 TSR. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") int32 AntiAliasingMethod;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bAmbientOcclusion;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bMotionBlur;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bChromaticAberration;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bDepthOfField;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bFilmGrain;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bBloom;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bLensFlares;
    /** Hardware ray-traced Lumen; only used when the GPU and project support it. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Graphics") bool bRayTracing;

    // --- Audio (0..1) -----------------------------------------------------------

    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Audio") float MasterVolume;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Audio") float MusicVolume;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Audio") float SFXVolume;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Audio") float AmbienceVolume;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Audio") float VoiceVolume;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Audio") bool bMuteWhenUnfocused;

    // --- Controls ---------------------------------------------------------------

    /** Multiplier on mouse look. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Controls") float MouseSensitivity;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Controls") bool bInvertLookY;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Controls") bool bInvertLookX;

    // --- Accessibility ----------------------------------------------------------

    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") bool bSubtitles;
    /** 0 small, 1 medium, 2 large, 3 extra large. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") int32 SubtitleSize;
    /** 0 none, 1 dim, 2 solid. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") int32 SubtitleBackground;
    /** Multiplier on the whole interface. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") float InterfaceScale;
    /** 0 off, 1 protanopia, 2 deuteranopia, 3 tritanopia. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") int32 ColorBlindMode;
    /** 1..10. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") int32 ColorBlindStrength;
    /** 0..1 multiplier for camera shakes. */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") float CameraShakeScale;
    /** 0..1 multiplier for emotional-pressure distortion effects (GDD 11.2). */
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") float DistortionIntensity;
    UPROPERTY(Config, BlueprintReadOnly, Category = "Settings|Accessibility") bool bReduceFlashing;

    /** Whether the hardware and project allow ray tracing at all. */
    static bool IsRayTracingAvailable();

    /**
     * On the first launch of a packaged game, benchmarks the machine and picks the
     * matching quality preset (GameUserSettings auto-detect), then saves. Does nothing
     * in the editor, or once it has run for the current AutoDetectVersion.
     */
    void AutoDetectQualityOnFirstRun();

    /** Applies the custom settings. World is used for audio; null uses the main audio device. */
    void ApplyCustomSettings(const UObject* WorldContext = nullptr);

    /** Resets the custom settings to their defaults (does not apply). */
    void SetCustomToDefaults();

    /** Broadcast after ApplyCustomSettings, for systems that cache values (camera FOV). */
    static FOnWWNSSettingsApplied OnSettingsApplied;

    // --- Key rebinding ------------------------------------------------------------

    /** Registers UWWNSSettingsConfig::RebindableContexts so rebinds apply for this player. */
    static UEnhancedInputUserSettings* RegisterRebindableContexts(const ULocalPlayer* LocalPlayer);

    /** Current key of a configured binding (or its default if unbound). */
    static FKey GetBoundKey(const ULocalPlayer* LocalPlayer, FName MappingName, const FKey& DefaultKey);

    /** Rebinds a configured binding. Applied and saved by ApplyKeyBindings. */
    static bool SetBoundKey(const ULocalPlayer* LocalPlayer, FName MappingName, const FKey& DefaultKey, const FKey& NewKey);

    static void ApplyKeyBindings(const ULocalPlayer* LocalPlayer);

    // UGameUserSettings
    virtual void ApplyNonResolutionSettings() override;
    virtual void SetToDefaults() override;

private:

    /**
     * Which auto-detect pass has run on this machine. Raise CurrentAutoDetectVersion
     * in the .cpp (for example after a big rendering change) to detect again once.
     */
    UPROPERTY(Config)
    int32 AutoDetectVersion = 0;
};
