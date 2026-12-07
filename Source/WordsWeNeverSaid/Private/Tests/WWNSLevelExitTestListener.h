#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WWNSLevelExit.h"
#include "WWNSLevelExitTestListener.generated.h"

UCLASS(Transient, NotBlueprintable, HideDropdown)
class UWWNSLevelExitTestListener : public UObject
{
    GENERATED_BODY()

public:

    void Listen(AWWNSLevelExit* LevelExit)
    {
        LevelExit->OnExitRefused.AddDynamic(this, &UWWNSLevelExitTestListener::HandleRefused);
        LevelExit->OnExitStarted.AddDynamic(this, &UWWNSLevelExitTestListener::HandleStarted);
        LevelExit->OnExitFinished.AddDynamic(this, &UWWNSLevelExitTestListener::HandleFinished);
    }

    int32 RefusedCount = 0;
    int32 StartedCount = 0;
    int32 FinishedCount = 0;

private:

    UFUNCTION()
    void HandleRefused(AWWNSLevelExit* LevelExit)
    {
        ++RefusedCount;
    }

    UFUNCTION()
    void HandleStarted(AWWNSLevelExit* LevelExit)
    {
        ++StartedCount;
    }

    UFUNCTION()
    void HandleFinished(AWWNSLevelExit* LevelExit)
    {
        ++FinishedCount;
    }
};
