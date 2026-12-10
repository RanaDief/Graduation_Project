#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "WWNSPressureSettings.generated.h"

class USoundBase;

USTRUCT(BlueprintType)
struct WORDSWENEVERSAID_API FWWNSPressureAudioLayer
{
    GENERATED_BODY()

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer")
    FName LayerName;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer")
    TSoftObjectPtr<USoundBase> Sound;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer", meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float StartPressure = 40.0f;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer", meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float FullPressure = 100.0f;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer", meta = (ClampMin = "0.0", ClampMax = "2.0"))
    float VolumeAtFull = 1.0f;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer", meta = (ClampMin = "0.1", ClampMax = "4.0"))
    float PitchAtStart = 1.0f;

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Layer", meta = (ClampMin = "0.1", ClampMax = "4.0"))
    float PitchAtFull = 1.0f;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Emotional Pressure"))
class WORDSWENEVERSAID_API UWWNSPressureSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:

    UWWNSPressureSettings();

    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    UPROPERTY(Config, EditAnywhere, Category = "Stages", meta = (ClampMin = "1", ClampMax = "99"))
    float MediumThreshold = 40.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Stages", meta = (ClampMin = "1", ClampMax = "99"))
    float HighThreshold = 70.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Maximum Pressure")
    bool bReturnToCheckpointAtMaximum = true;

    UPROPERTY(Config, EditAnywhere, Category = "Maximum Pressure", meta = (ClampMin = "0.0", EditCondition = "bReturnToCheckpointAtMaximum"))
    float CollapseFadeSeconds = 2.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Audio")
    TArray<FWWNSPressureAudioLayer> AudioLayers;

    UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0.1"))
    float AudioRiseSeconds = 4.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0.1"))
    float AudioFallSeconds = 6.0f;

    static const UWWNSPressureSettings* Get() { return GetDefault<UWWNSPressureSettings>(); }
};
