
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "WWNSLightingPresetController.generated.h"

class IConsoleObject;

/** One lighting preset: the actors (lights, post-process volumes, sky planes...) shown while it is active. */
USTRUCT(BlueprintType)
struct FWWNSLightingPreset
{
    GENERATED_BODY()

    /** Short code used by the console command and in logs, e.g. M-N or Nocturnal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Preset")
    FName Name;

    /** Readable name shown when the preset is switched in game. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Preset")
    FText DisplayName;

    /**
     * Outliner folder holding this preset's actors, e.g. LightingPresets/M-N.
     * Used by "Gather Actors From Folders"; sub-folders are included.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Preset")
    FName EditorFolder;

    /**
     * Actors that belong to this preset. An actor may belong to several
     * presets; it is shown while any of them is active. Actors in no preset are
     * never touched.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Preset")
    TArray<TObjectPtr<AActor>> Actors;

    /**
     * Shared scenery hidden while this preset is active and shown otherwise,
     * e.g. the rainy night skyline behind the window for a daylight preset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Preset")
    TArray<TObjectPtr<AActor>> HideActors;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLightingPresetChanged, int32, PresetIndex, FName, PresetName);

/**
 * Keeps several lighting setups in one map and shows exactly one of them.
 *
 * Each preset is a group of actors, normally one outliner folder under
 * LightingPresets/. Switching hides every managed actor that is not in the
 * active preset (lights stop lighting, post-process volumes are disabled) and
 * shows the rest. Works in the editor (pick Active Preset in the details
 * panel) and in game (keys, console command or Blueprint).
 *
 * In game:
 *   NextPresetKey / PreviousPresetKey   cycle through the presets
 *   wwns.LightingPreset <name|index>    switch directly; no argument lists them
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNSLightingPresetController : public AActor
{
    GENERATED_BODY()

public:

    AWWNSLightingPresetController();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Presets")
    TArray<FWWNSLightingPreset> Presets;

    /** The preset shown in the editor and at the start of play. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Presets", meta = (ClampMin = "0"))
    int32 ActivePreset = 0;

    /** Let the keys below switch presets while playing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Presets|Input")
    bool bAllowRuntimeSwitching = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Presets|Input")
    FKey NextPresetKey = EKeys::RightBracket;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Presets|Input")
    FKey PreviousPresetKey = EKeys::LeftBracket;

    /** Briefly print the preset's name on screen when it changes in game (not in Shipping). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting Presets|Input")
    bool bShowPresetName = true;

    UPROPERTY(BlueprintAssignable, Category = "Lighting Presets")
    FOnLightingPresetChanged OnPresetChanged;

    /** Show preset Index and hide every other managed actor. Returns false for a bad index. */
    UFUNCTION(BlueprintCallable, Category = "Lighting Presets")
    bool ApplyPreset(int32 Index);

    /** Show the preset called Name (case-insensitive). */
    UFUNCTION(BlueprintCallable, Category = "Lighting Presets")
    bool ApplyPresetByName(FName Name);

    UFUNCTION(BlueprintCallable, Category = "Lighting Presets")
    void NextPreset();

    UFUNCTION(BlueprintCallable, Category = "Lighting Presets")
    void PreviousPreset();

    UFUNCTION(BlueprintPure, Category = "Lighting Presets")
    FName GetActivePresetName() const;

    UFUNCTION(BlueprintPure, Category = "Lighting Presets")
    int32 FindPreset(FName Name) const;

#if WITH_EDITOR
    /** Fill each preset's Actors from the actors in its EditorFolder, then show the active preset. */
    UFUNCTION(CallInEditor, Category = "Lighting Presets")
    void GatherActorsFromFolders();

    /** Show the next preset in the editor viewport. */
    UFUNCTION(CallInEditor, Category = "Lighting Presets")
    void ShowNextPresetInEditor();

    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

protected:

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    void BindKeys();
    void HandleConsoleCommand(const TArray<FString>& Args);
    static void SetActorShown(AActor* Actor, bool bShow, bool bMarkDirty);

    IConsoleObject* ConsoleCommand = nullptr;
};
