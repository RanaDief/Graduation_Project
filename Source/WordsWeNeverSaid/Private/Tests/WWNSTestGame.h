#pragma once

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "WWNSEmotionalPressureSubsystem.h"
#include "WWNSPressureSettings.h"
#include "WWNSPressureTestListener.h"

namespace WWNSTests
{
    struct FPressureTestGame
    {
        UGameInstance* GameInstance = nullptr;
        UWorld* World = nullptr;
        UWWNSEmotionalPressureSubsystem* Pressure = nullptr;
        UWWNSPressureTestListener* Listener = nullptr;

        FPressureTestGame()
        {
            GameInstance = NewObject<UGameInstance>(GEngine);
            GameInstance->AddToRoot();
            GameInstance->InitializeStandalone();
            World = GameInstance->GetWorld();
            Pressure = GameInstance->GetSubsystem<UWWNSEmotionalPressureSubsystem>();
            Listener = NewObject<UWWNSPressureTestListener>();
            Listener->AddToRoot();
            if (Pressure)
            {
                Listener->Listen(Pressure);
            }
        }

        ~FPressureTestGame()
        {
            Listener->RemoveFromRoot();
            GameInstance->Shutdown();
            if (World)
            {
                GEngine->DestroyWorldContext(World);
                World->DestroyWorld(false);
            }
            GameInstance->RemoveFromRoot();
        }
    };

    struct FScopedPressureSettings
    {
        UWWNSPressureSettings* Settings = GetMutableDefault<UWWNSPressureSettings>();
        bool bReturnToCheckpoint = Settings->bReturnToCheckpointAtMaximum;
        float FadeSeconds = Settings->CollapseFadeSeconds;
        float Medium = Settings->MediumThreshold;
        float High = Settings->HighThreshold;

        FScopedPressureSettings(bool bInReturnToCheckpoint)
        {
            Settings->bReturnToCheckpointAtMaximum = bInReturnToCheckpoint;
            Settings->CollapseFadeSeconds = 0.0f;
            Settings->MediumThreshold = 40.0f;
            Settings->HighThreshold = 70.0f;
        }

        ~FScopedPressureSettings()
        {
            Settings->bReturnToCheckpointAtMaximum = bReturnToCheckpoint;
            Settings->CollapseFadeSeconds = FadeSeconds;
            Settings->MediumThreshold = Medium;
            Settings->HighThreshold = High;
        }
    };

    inline void AdvanceTimers(UWorld* World, float Seconds)
    {
        ++GFrameCounter;
        World->GetTimerManager().Tick(0.0f);
        ++GFrameCounter;
        World->GetTimerManager().Tick(Seconds);
    }
}
