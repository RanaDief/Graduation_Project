#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "WWNSPressureSettings.generated.h"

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

    static const UWWNSPressureSettings* Get() { return GetDefault<UWWNSPressureSettings>(); }
};
