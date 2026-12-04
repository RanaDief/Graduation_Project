
#include "MemoryEchoSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryEchoDataAsset.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "WWNSLogLibrary.h"
#include "WWNSSubtitleLine.h"

namespace
{
    /** Above the memory screen and the rest of the game UI. */
    constexpr int32 SubtitleZOrder = 500;
    constexpr float AudioFadeOutSeconds = 1.0f;

    /** How long a subtitle with no audio stays: long enough to read it. */
    float ReadingSeconds(const FText& Text)
    {
        return FMath::Clamp(1.5f + 0.06f * Text.ToString().Len(), 3.0f, 12.0f);
    }
}

void UMemoryEchoSubsystem::Deinitialize()
{
    TArray<FName> IDs;
    Presentations.GetKeys(IDs);
    for (const FName& ID : IDs)
    {
        if (FPresentation* P = Presentations.Find(ID))
        {
            StopPresentation(P->Memory.Get());
        }
    }
    Presentations.Reset();

    if (SubtitleWidget.IsValid())
    {
        if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
        {
            Viewport->RemoveViewportWidgetContent(SubtitleWidget.ToSharedRef());
        }
        SubtitleWidget.Reset();
    }
    Super::Deinitialize();
}

bool UMemoryEchoSubsystem::ActivateMemory(UMemoryEchoDataAsset* Memory)
{
    return ActivateMemoryFrom(Memory, nullptr);
}

bool UMemoryEchoSubsystem::ActivateMemoryFrom(UMemoryEchoDataAsset* Memory, AActor* Source)
{
    // 1. Validate the memory asset
    if (!IsValid(Memory))
    {
        return false;
    }

    // 2. Validate its unique ID
    if (Memory->MemoryID.IsNone())
    {
        return false;
    }

    // 3. Prevent duplicate activation
    if (ActivatedMemoryIDs.Contains(Memory->MemoryID))
    {
        return false;
    }

    // 4. Register the activated memory
    ActivatedMemoryIDs.Add(Memory->MemoryID);

    // 5. Notify all listeners: the UI, then the pressure system
    OnMemoryActivated.Broadcast(Memory);
    if (!FMath::IsNearlyZero(Memory->PressureDelta))
    {
        OnMemoryPressureChange.Broadcast(Memory, Memory->PressureDelta);
    }

    // 6. Audio, VFX and subtitle: now, or as soon as the assets have loaded
    PreloadPresentation(Memory);
    FPresentation& Presentation = Presentations.FindChecked(Memory->MemoryID);
    Presentation.Source = Source;
    Presentation.bWantsPlay = true;
    if (!Presentation.Load.IsValid() || Presentation.Load->HasLoadCompleted())
    {
        StartPresentation(Presentation);
    }

    return true;
}

void UMemoryEchoSubsystem::PreloadPresentation(UMemoryEchoDataAsset* Memory)
{
    if (!IsValid(Memory) || Memory->MemoryID.IsNone())
    {
        return;
    }

    FPresentation& Presentation = Presentations.FindOrAdd(Memory->MemoryID);
    Presentation.Memory = Memory;
    if (Presentation.Load.IsValid())
    {
        return; // already loading or loaded
    }

    const TArray<FSoftObjectPath> Assets = Memory->GetPresentationAssets();
    if (Assets.Num() == 0)
    {
        return; // nothing to load
    }

    // The handle keeps the assets loaded until StopPresentation releases it.
    Presentation.Load = UAssetManager::GetStreamableManager().RequestAsyncLoad(
        Assets,
        FStreamableDelegate::CreateUObject(this, &UMemoryEchoSubsystem::OnPresentationLoaded, Memory->MemoryID),
        FStreamableManager::AsyncLoadHighPriority);
}

void UMemoryEchoSubsystem::OnPresentationLoaded(FName MemoryID)
{
    // Stopped, or not activated yet (a preload): nothing to start.
    FPresentation* Presentation = Presentations.Find(MemoryID);
    if (Presentation && Presentation->bWantsPlay && !Presentation->bPlaying)
    {
        StartPresentation(*Presentation);
    }
}

void UMemoryEchoSubsystem::StartPresentation(FPresentation& Presentation)
{
    UMemoryEchoDataAsset* Memory = Presentation.Memory.Get();
    if (!Memory || Presentation.bPlaying)
    {
        return;
    }
    Presentation.bPlaying = true;

    // Effects need a place in the world: the source, or else the player.
    AActor* Source = Presentation.Source.Get();
    if (!Source)
    {
        Source = UGameplayStatics::GetPlayerPawn(GetGameInstance()->GetWorld(), 0);
    }
    UObject* WorldContext = Source ? static_cast<UObject*>(Source) : GetGameInstance()->GetWorld();

    TArray<FString> Played;
    float AudioSeconds = 0.0f;

    if (USoundBase* Sound = Memory->EchoAudio.Get())
    {
        // Inside the player's head, so 2D; auto-destroyed when it finishes.
        Presentation.Audio = UGameplayStatics::SpawnSound2D(WorldContext, Sound);
        AudioSeconds = Sound->GetDuration();
        Played.Add(FString::Printf(TEXT("audio %s (%.1fs)"), *Sound->GetName(), AudioSeconds));
    }
    else if (!Memory->EchoAudio.IsNull())
    {
        UWWNSLogLibrary::LogMemoryEvent(Memory->MemoryID,
            FString::Printf(TEXT("EchoAudio %s failed to load"), *Memory->EchoAudio.ToString()), false, this);
    }

    if (UNiagaraSystem* System = Memory->EchoVFX.Get())
    {
        if (Source && Source->GetRootComponent())
        {
            Presentation.VFX = UNiagaraFunctionLibrary::SpawnSystemAttached(
                System, Source->GetRootComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
                EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true);
            Played.Add(FString::Printf(TEXT("VFX %s on %s"), *System->GetName(), *Source->GetName()));
        }
        else
        {
            UWWNSLogLibrary::LogMemoryEvent(Memory->MemoryID, TEXT("EchoVFX skipped: no source or player to place it on"), false, this);
        }
    }
    else if (!Memory->EchoVFX.IsNull())
    {
        UWWNSLogLibrary::LogMemoryEvent(Memory->MemoryID,
            FString::Printf(TEXT("EchoVFX %s failed to load"), *Memory->EchoVFX.ToString()), false, this);
    }

    if (!Memory->SubtitleText.IsEmpty())
    {
        // As long as the audio, but never shorter than it takes to read. A
        // looping sound has no length; its subtitle stays until the echo stops.
        const bool bLooping = AudioSeconds >= INDEFINITELY_LOOPING_DURATION;
        ShowSubtitle(Memory, bLooping ? 0.0f : FMath::Max(AudioSeconds, ReadingSeconds(Memory->SubtitleText)));
        Played.Add(TEXT("subtitle"));
    }

    if (Played.Num() > 0)
    {
        UWWNSLogLibrary::LogMemoryEvent(Memory->MemoryID, TEXT("presentation: ") + FString::Join(Played, TEXT(", ")), true, this);
    }
}

void UMemoryEchoSubsystem::StopPresentation(UMemoryEchoDataAsset* Memory)
{
    if (!Memory)
    {
        return;
    }

    FPresentation Presentation;
    if (!Presentations.RemoveAndCopyValue(Memory->MemoryID, Presentation))
    {
        return;
    }

    if (UAudioComponent* Audio = Presentation.Audio.Get())
    {
        Audio->FadeOut(AudioFadeOutSeconds, 0.0f);
    }
    if (UNiagaraComponent* VFX = Presentation.VFX.Get())
    {
        VFX->Deactivate(); // lets live particles finish, then auto-destroys
    }
    HideSubtitle(Memory);

    // Dropping the handle lets the assets unload once nothing else uses them;
    // a load still in flight is cancelled.
    if (Presentation.Load.IsValid())
    {
        if (Presentation.Load->HasLoadCompleted())
        {
            Presentation.Load->ReleaseHandle();
        }
        else
        {
            Presentation.Load->CancelHandle();
        }
    }
}

void UMemoryEchoSubsystem::ShowSubtitle(UMemoryEchoDataAsset* Memory, float Seconds)
{
    UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
    if (Viewport && !SubtitleWidget.IsValid())
    {
        SubtitleWidget = SNew(SWWNSSubtitleLine);
    }
    if (Viewport && !SubtitleWidget->GetParentWidget().IsValid())
    {
        Viewport->AddViewportWidgetContent(SubtitleWidget.ToSharedRef(), SubtitleZOrder);
    }
    if (SubtitleWidget.IsValid())
    {
        SubtitleWidget->SetLine(Memory->SubtitleText);
    }

    SubtitleMemoryID = Memory->MemoryID;
    OnMemorySubtitle.Broadcast(Memory, Memory->SubtitleText);

    FTimerManager& Timers = GetGameInstance()->GetTimerManager();
    Timers.ClearTimer(SubtitleTimer);
    if (Seconds > 0.0f)
    {
        TWeakObjectPtr<UMemoryEchoDataAsset> WeakMemory = Memory;
        Timers.SetTimer(SubtitleTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakMemory]()
        {
            HideSubtitle(WeakMemory.Get());
        }), Seconds, false);
    }
}

void UMemoryEchoSubsystem::HideSubtitle(UMemoryEchoDataAsset* Memory)
{
    // Only the memory that owns the line may clear it.
    if (!Memory || SubtitleMemoryID != Memory->MemoryID)
    {
        return;
    }
    SubtitleMemoryID = NAME_None;
    GetGameInstance()->GetTimerManager().ClearTimer(SubtitleTimer);
    if (SubtitleWidget.IsValid())
    {
        SubtitleWidget->SetLine(FText::GetEmpty());
    }
    OnMemorySubtitle.Broadcast(Memory, FText::GetEmpty());
}
