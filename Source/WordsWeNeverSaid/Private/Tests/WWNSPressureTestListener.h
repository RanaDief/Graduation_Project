#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WWNSEmotionalPressureSubsystem.h"
#include "WWNSPressureTestListener.generated.h"

UCLASS(Transient, NotBlueprintable, HideDropdown)
class UWWNSPressureTestListener : public UObject
{
    GENERATED_BODY()

public:

    void Listen(UWWNSEmotionalPressureSubsystem* Subsystem)
    {
        Subsystem->OnPressureChanged.AddDynamic(this, &UWWNSPressureTestListener::HandleChanged);
        Subsystem->OnPressureThresholdReached.AddDynamic(this, &UWWNSPressureTestListener::HandleStage);
        Subsystem->OnPressureCritical.AddDynamic(this, &UWWNSPressureTestListener::HandleCritical);
    }

    int32 ChangedCount = 0;
    float LastPressure = 0.0f;
    FName LastSource;
    TArray<TPair<EWWNSPressureStage, EWWNSPressureStage>> StageChanges;
    int32 CriticalCount = 0;

private:

    UFUNCTION()
    void HandleChanged(float NewPressure, float OldPressure, FName Source)
    {
        ++ChangedCount;
        LastPressure = NewPressure;
        LastSource = Source;
    }

    UFUNCTION()
    void HandleStage(EWWNSPressureStage NewStage, EWWNSPressureStage OldStage)
    {
        StageChanges.Emplace(NewStage, OldStage);
    }

    UFUNCTION()
    void HandleCritical()
    {
        ++CriticalCount;
    }
};
