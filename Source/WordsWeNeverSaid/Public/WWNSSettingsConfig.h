#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "WWNSSettingsConfig.generated.h"

class UInputMappingContext;
class UWWNSSubtitleWidget;
class USoundClass;
class USoundMix;

/** One rebindable key shown in Settings > Controls. */
USTRUCT(BlueprintType)
struct FWWNSKeyBindingEntry
{
    GENERATED_BODY()

    /** Label shown in the menu, e.g. "Move Forward". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key Binding")
    FText DisplayName;

    /** Player Mappable Key Settings name on the Input Action, e.g. "Move". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key Binding")
    FName MappingName;

    /**
     * The key this entry has by default in the mapping context. Picks the
     * right slot when one action has several keys (W/A/S/D for Move).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key Binding")
    FKey DefaultKey;

    /**
     * Keys must be unique within a group: binding a key another entry of the
     * group uses swaps the two. Use separate groups for keys that are never
     * active together (exploring vs. inspecting).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Key Binding")
    int32 Group = 0;
};

/**
 * Project-wide references the settings need: the sound classes the volume
 * sliders control, the keys the player can rebind, and the subtitle widget.
 * Project Settings > Game > WWNS Settings (saved in DefaultGame.ini).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "WWNS Settings"))
class WORDSWENEVERSAID_API UWWNSSettingsConfig : public UDeveloperSettings
{
    GENERATED_BODY()

public:

    /** Sound mix the per-category volume overrides are applied through. */
    UPROPERTY(Config, EditAnywhere, Category = "Audio")
    TSoftObjectPtr<USoundMix> VolumeMix;

    UPROPERTY(Config, EditAnywhere, Category = "Audio")
    TSoftObjectPtr<USoundClass> MusicClass;

    UPROPERTY(Config, EditAnywhere, Category = "Audio")
    TSoftObjectPtr<USoundClass> SFXClass;

    UPROPERTY(Config, EditAnywhere, Category = "Audio")
    TSoftObjectPtr<USoundClass> AmbienceClass;

    UPROPERTY(Config, EditAnywhere, Category = "Audio")
    TSoftObjectPtr<USoundClass> VoiceClass;

    /** Mapping contexts whose player-mappable keys can be rebound. */
    UPROPERTY(Config, EditAnywhere, Category = "Controls")
    TArray<TSoftObjectPtr<UInputMappingContext>> RebindableContexts;

    /** Keys listed in Settings > Controls, in order. */
    UPROPERTY(Config, EditAnywhere, Category = "Controls")
    TArray<FWWNSKeyBindingEntry> KeyBindings;

    /** Widget that shows subtitles (WBP_Subtitles). Docs/UI/Subtitles.md */
    UPROPERTY(Config, EditAnywhere, Category = "Subtitles")
    TSoftClassPtr<UWWNSSubtitleWidget> SubtitleWidgetClass;

    virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
