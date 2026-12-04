#include "WWNSPerfOverlaySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SViewport.h"
#include "WWNSLog.h"
#include "WWNSPerfOverlay.h"

extern TAutoConsoleVariable<int32> CVarWWNSPerfOverlay;
extern TAutoConsoleVariable<int32> CVarWWNSPerfOverlayCorner;

namespace
{
    /** Above menus and HUD. */
    constexpr int32 OverlayZOrder = 10000;
    const FKey ToggleKey = EKeys::F3;

    /** Sees F3 before any widget, so it works in menus, gameplay and while paused. */
    class FPerfOverlayInput : public IInputProcessor
    {
    public:
        explicit FPerfOverlayInput(TWeakObjectPtr<UWWNSPerfOverlaySubsystem> InOwner, TFunction<bool()> InIsFocused)
            : Owner(InOwner), IsFocused(MoveTemp(InIsFocused))
        {
        }

        virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

        virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            if (Event.GetKey() != ToggleKey || !Owner.IsValid() || !IsFocused())
            {
                return false;
            }
            if (!Event.IsRepeat())
            {
                UWWNSPerfOverlaySubsystem::CyclePerfOverlay();
            }
            return true;
        }

        virtual const TCHAR* GetDebugName() const override { return TEXT("WWNSPerfOverlay"); }

    private:
        TWeakObjectPtr<UWWNSPerfOverlaySubsystem> Owner;
        TFunction<bool()> IsFocused;
    };

    FString CleanMapName(const UWorld* World)
    {
        return World ? UWorld::RemovePIEPrefix(World->GetMapName()) : FString();
    }
}

bool UWWNSPerfOverlaySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return !IsRunningDedicatedServer() && !IsRunningCommandlet() && Super::ShouldCreateSubsystem(Outer);
#endif
}

void UWWNSPerfOverlaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!FSlateApplication::IsInitialized())
    {
        return;
    }

    Data = MakeShared<FWWNSPerfData>();
    Data->BeginSegment(CleanMapName(GetGameInstance()->GetWorld()));
    SAssignNew(Root, SBox)
        .Padding(12.0f)
        .Visibility(EVisibility::HitTestInvisible)
        [
            SAssignNew(Overlay, SWWNSPerfOverlay, Data.ToSharedRef())
        ];

    if (FParse::Param(FCommandLine::Get(), TEXT("PerfOverlay")))
    {
        CVarWWNSPerfOverlay->Set(2, ECVF_SetByCommandline);
    }

    InputProcessor = MakeShared<FPerfOverlayInput>(this, [this]() { return IsGameViewportFocused(); });
    FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor);
    PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UWWNSPerfOverlaySubsystem::OnPostLoadMap);
    bInitialized = true;
}

void UWWNSPerfOverlaySubsystem::Deinitialize()
{
    if (bInitialized)
    {
        LogSummary(TEXT("game quit"), FString());
        if (BoundViewport.IsValid())
        {
            BoundViewport->OnCloseRequested().Remove(CloseRequestedHandle);
        }
        FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
        }
        if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
        {
            Viewport->RemoveViewportWidgetContent(Root.ToSharedRef());
        }
        bInitialized = false;
    }
    InputProcessor.Reset();
    Overlay.Reset();
    Root.Reset();
    Data.Reset();
    Super::Deinitialize();
}

void UWWNSPerfOverlaySubsystem::CyclePerfOverlay()
{
    const int32 Next = (FMath::Clamp(CVarWWNSPerfOverlay.GetValueOnGameThread(), 0, 2) + 1) % 3;
    CVarWWNSPerfOverlay->Set(Next, ECVF_SetByConsole);
}

ETickableTickType UWWNSPerfOverlaySubsystem::GetTickableTickType() const
{
    return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

bool UWWNSPerfOverlaySubsystem::IsTickable() const
{
    return bInitialized;
}

TStatId UWWNSPerfOverlaySubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UWWNSPerfOverlaySubsystem, STATGROUP_Tickables);
}

void UWWNSPerfOverlaySubsystem::Tick(float)
{
    Data->Mode = FMath::Clamp(CVarWWNSPerfOverlay.GetValueOnGameThread(), 0, 2);
    Data->Tick(GetGameInstance());
    UpdateViewportWidget();
}

void UWWNSPerfOverlaySubsystem::UpdateViewportWidget()
{
    UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
    if (!Viewport)
    {
        return;
    }

    // The viewport is created after the game instance, and is replaced if the window is
    // recreated, so attach whenever the panel has no parent.
    if (!Root->GetParentWidget().IsValid())
    {
        Viewport->AddViewportWidgetContent(Root.ToSharedRef(), OverlayZOrder);
    }

    // Closing the window on Linux force-quits (no Deinitialize), so log the summary when
    // the close is requested.
    if (BoundViewport.Get() != Viewport)
    {
        if (BoundViewport.IsValid())
        {
            BoundViewport->OnCloseRequested().Remove(CloseRequestedHandle);
        }
        BoundViewport = Viewport;
        CloseRequestedHandle = Viewport->OnCloseRequested().AddUObject(this, &UWWNSPerfOverlaySubsystem::OnViewportCloseRequested);
    }

    Root->SetVisibility(Data->Mode > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed);

    const int32 Corner = FMath::Clamp(CVarWWNSPerfOverlayCorner.GetValueOnGameThread(), 0, 3);
    if (Corner != AppliedCorner)
    {
        AppliedCorner = Corner;
        Root->SetHAlign(Corner % 2 == 0 ? HAlign_Left : HAlign_Right);
        Root->SetVAlign(Corner < 2 ? VAlign_Top : VAlign_Bottom);
    }
}

void UWWNSPerfOverlaySubsystem::OnPostLoadMap(UWorld* World)
{
    if (!World || World->GetGameInstance() != GetGameInstance())
    {
        return;
    }
    LogSummary(TEXT("map changed"), CleanMapName(World));
}

void UWWNSPerfOverlaySubsystem::OnViewportCloseRequested(FViewport*)
{
    LogSummary(TEXT("window closed"), FString());
}

void UWWNSPerfOverlaySubsystem::LogSummary(const TCHAR* Reason, const FString& NextMap)
{
    if (Data->HasSegmentFrames()) // not for the empty world the game starts in
    {
        UE_LOG(LogWWNSPerf, Log, TEXT("Perf summary (%s) %s"), Reason, *Data->GetSegmentSummary());
    }
    Data->BeginSegment(NextMap);
}

bool UWWNSPerfOverlaySubsystem::IsGameViewportFocused() const
{
    if (!GIsEditor)
    {
        return true; // packaged game: the whole window is the game
    }
    // In the editor, only react while this PIE viewport has focus, so F3 still works in editor panels.
    const UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
    const TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
    return ViewportWidget.IsValid() && (ViewportWidget->HasAnyUserFocusOrFocusedDescendants());
}
