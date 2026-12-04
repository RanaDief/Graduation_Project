#include "WWNSSubtitleSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/UObjectGlobals.h"
#include "WWNSLog.h"
#include "WWNSSettingsConfig.h"
#include "WWNSSubtitleWidget.h"

namespace
{
    /** Above the game UI and memory screens, below the performance overlay. */
    constexpr int32 SubtitleZOrder = 500;
}

bool UWWNSSubtitleSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UWWNSSubtitleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UWWNSSubtitleSubsystem::OnPostLoadMap);
}

void UWWNSSubtitleSubsystem::Deinitialize()
{
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
    Queue.Reset();
    Current = FWWNSSubtitle();
    if (Widget)
    {
        Widget->RemoveFromParent();
        Widget = nullptr;
    }
    Super::Deinitialize();
}

int32 UWWNSSubtitleSubsystem::ShowSubtitle(const FText& Text, float Duration, const FText& Speaker, EWWNSSubtitlePriority Priority)
{
    if (Text.IsEmpty())
    {
        return 0;
    }

    FWWNSSubtitle Line;
    Line.Id = NextId++;
    Line.Text = Text;
    Line.Speaker = Speaker;
    Line.Duration = Duration == 0.0f ? GetReadingSeconds(Text) : Duration;
    Line.Priority = Priority;

    if (!Current.IsValid() || Priority >= Current.Priority)
    {
        // The line it replaces is dropped: it has been interrupted, not postponed.
        SetCurrent(Line);
    }
    else
    {
        const int32 Index = Queue.IndexOfByPredicate([Priority](const FWWNSSubtitle& Q) { return Q.Priority < Priority; });
        Queue.Insert(Line, Index == INDEX_NONE ? Queue.Num() : Index);
    }
    return Line.Id;
}

void UWWNSSubtitleSubsystem::ClearSubtitle(int32 Id)
{
    if (Id == 0)
    {
        return;
    }
    if (Current.Id == Id)
    {
        ShowNextQueued();
        return;
    }
    Queue.RemoveAll([Id](const FWWNSSubtitle& Q) { return Q.Id == Id; });
}

void UWWNSSubtitleSubsystem::ClearAllSubtitles()
{
    Queue.Reset();
    if (Current.IsValid())
    {
        SetCurrent(FWWNSSubtitle());
    }
}

bool UWWNSSubtitleSubsystem::IsSubtitleActive(int32 Id) const
{
    return Id != 0 && (Current.Id == Id || Queue.ContainsByPredicate([Id](const FWWNSSubtitle& Q) { return Q.Id == Id; }));
}

float UWWNSSubtitleSubsystem::GetReadingSeconds(const FText& Text)
{
    return FMath::Clamp(1.5f + 0.06f * Text.ToString().Len(), 3.0f, 12.0f);
}

void UWWNSSubtitleSubsystem::Tick(float DeltaTime)
{
    // Hold while the game is paused, so a line is not missed behind the pause menu.
    const UWorld* World = GetGameInstance()->GetWorld();
    if (World && World->IsPaused())
    {
        return;
    }
    Remaining -= DeltaTime;
    if (Remaining <= 0.0f)
    {
        ShowNextQueued();
    }
}

ETickableTickType UWWNSSubtitleSubsystem::GetTickableTickType() const
{
    return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

TStatId UWWNSSubtitleSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UWWNSSubtitleSubsystem, STATGROUP_Tickables);
}

void UWWNSSubtitleSubsystem::SetCurrent(const FWWNSSubtitle& Line)
{
    Current = Line;
    Remaining = Line.Duration;
    UpdateWidget();
    OnSubtitleChanged.Broadcast(Current);
}

void UWWNSSubtitleSubsystem::ShowNextQueued()
{
    if (Queue.Num() > 0)
    {
        SetCurrent(Queue[0]);
        Queue.RemoveAt(0);
    }
    else
    {
        SetCurrent(FWWNSSubtitle());
    }
}

void UWWNSSubtitleSubsystem::UpdateWidget()
{
    if (!Current.IsValid())
    {
        if (Widget)
        {
            Widget->HideSubtitle();
        }
        return;
    }
    if (UWWNSSubtitleWidget* W = EnsureWidget())
    {
        W->ShowSubtitle(Current);
    }
}

UWWNSSubtitleWidget* UWWNSSubtitleSubsystem::EnsureWidget()
{
    if (!Widget)
    {
        const UWWNSSettingsConfig* Config = GetDefault<UWWNSSettingsConfig>();
        UClass* WidgetClass = Config->SubtitleWidgetClass.LoadSynchronous();
        if (!WidgetClass)
        {
            if (!bWarnedNoWidget)
            {
                bWarnedNoWidget = true;
                UE_LOG(LogWWNSUI, Warning, TEXT("Subtitles: no Subtitle Widget Class in Project Settings > WWNS Settings; lines are not shown."));
            }
            return nullptr;
        }
        Widget = CreateWidget<UWWNSSubtitleWidget>(GetGameInstance(), WidgetClass);
    }

    // Viewport widgets are removed on map travel; add it back when needed.
    if (Widget && !Widget->IsInViewport())
    {
        Widget->AddToViewport(SubtitleZOrder);
    }
    return Widget;
}

void UWWNSSubtitleSubsystem::OnPostLoadMap(UWorld* World)
{
    if (World && World->GetGameInstance() == GetGameInstance())
    {
        ClearAllSubtitles();
    }
}
