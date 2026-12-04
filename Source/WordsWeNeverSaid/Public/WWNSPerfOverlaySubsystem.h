#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "WWNSPerfOverlaySubsystem.generated.h"

class FWWNSPerfData;
class IInputProcessor;
class SBox;
class SWWNSPerfOverlay;
class UGameViewportClient;
class UWorld;
class FViewport;

/**
 * In-game performance overlay for testing: FPS, 1% lows, hitches, game/render/RHI/GPU
 * times, CPU and GPU usage, VRAM and RAM, GPU temperature, clock and power, draw calls,
 * the rendering settings in effect, and a frame-time graph.
 *
 * Exists in Development builds and in PIE; never in Shipping.
 *   F3                          cycle off / compact / full
 *   wwns.PerfOverlay 0|1|2      same, from the console
 *   wwns.PerfOverlay.Corner 0-3 top left, top right, bottom left, bottom right
 *   wwns.PerfOverlay.Scale 1.5  bigger text
 *   -PerfOverlay                launch argument: start with the full panel
 *
 * A summary per map is written to the log (LogWWNSPerf) when the map changes, the window is
 * closed or the game quits.
 * Docs: Docs/Tech/Performance-Overlay.md
 */
UCLASS()
class WORDSWENEVERSAID_API UWWNSPerfOverlaySubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // FTickableGameObject
    virtual void Tick(float DeltaTime) override;
    virtual ETickableTickType GetTickableTickType() const override;
    virtual bool IsTickable() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;

    /** Cycles the overlay: off, compact, full. Same as F3. */
    UFUNCTION(BlueprintCallable, Category = "Performance")
    static void CyclePerfOverlay();

private:
    void UpdateViewportWidget();
    void OnPostLoadMap(UWorld* World);
    void OnViewportCloseRequested(FViewport* Viewport);
    /** Logs the current map's summary, if it has frames, and starts a fresh one. */
    void LogSummary(const TCHAR* Reason, const FString& NextMap);
    bool IsGameViewportFocused() const;

    TSharedPtr<FWWNSPerfData> Data;
    TSharedPtr<SBox> Root;
    TSharedPtr<SWWNSPerfOverlay> Overlay;
    TSharedPtr<IInputProcessor> InputProcessor;
    FDelegateHandle PostLoadMapHandle;
    TWeakObjectPtr<UGameViewportClient> BoundViewport;
    FDelegateHandle CloseRequestedHandle;
    int32 AppliedCorner = -1;
    bool bInitialized = false;
};
