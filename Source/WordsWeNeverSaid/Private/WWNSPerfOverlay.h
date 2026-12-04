#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class FWWNSHardwareMonitor;
class UGameInstance;

/** One coloured run of text on an overlay line. */
struct FWWNSPerfSegment
{
    FString Text;
    FLinearColor Color;
};
using FWWNSPerfLine = TArray<FWWNSPerfSegment>;

/**
 * Collects the overlay's numbers. Frame times are recorded every frame; the text is
 * rebuilt a few times a second so it stays readable.
 *
 * Also keeps a summary per map ("segment") that is written to the log when the map
 * changes and when the game closes, so a play session can be reviewed afterwards.
 */
class FWWNSPerfData
{
public:
    FWWNSPerfData();
    ~FWWNSPerfData();

    /** Call once per frame. */
    void Tick(UGameInstance* GameInstance);

    /** Starts a new per-map summary (and ignores the load hitch). */
    void BeginSegment(const FString& MapName);

    /** One-line summary of the current segment, for the log. */
    FString GetSegmentSummary() const;
    bool HasSegmentFrames() const { return SegmentFrames > 0; }

    // --- Read by the widget --------------------------------------------------------
    int32 Mode = 0; // 0 off, 1 compact, 2 full
    FWWNSPerfLine CompactLine;
    TArray<FWWNSPerfLine> Lines;

    static constexpr int32 GraphSamples = 240;
    TArray<float> FrameGraph; // ms, ring buffer
    TArray<float> GpuGraph;   // ms, ring buffer
    int32 GraphHead = 0;      // next write index (oldest sample)

private:
    void RebuildText(UGameInstance* GameInstance);

    TUniquePtr<FWWNSHardwareMonitor> Hardware;

    double LastTime = 0.0;
    double LastTextTime = 0.0;
    double LastHardwareTime = 0.0;
    int32 FramesToSkip = 0;

    // Smoothed (running average) per-frame times, ms.
    float FrameMs = 0.0f, GameMs = 0.0f, RenderMs = 0.0f, RhiMs = 0.0f, GpuMs = 0.0f;
    float CpuPercent = 0.0f;

    // Long history for average FPS and 1% lows (about 10 s at 100 FPS).
    static constexpr int32 LongSamples = 1000;
    TArray<float> LongHistory;
    int32 LongHead = 0;
    int32 LongCount = 0;

    // Current segment (map).
    FString SegmentMap;
    double SegmentStart = 0.0;
    int64 SegmentFrames = 0;
    double SegmentFrameMsSum = 0.0;
    float SegmentWorstMs = 0.0f;
    int32 SegmentHitches = 0;
    double LastHitchTime = -1.0;
    float SegmentMaxGpuTemp = -1.0f;
    int64 SegmentPeakVram = -1;
    uint64 SegmentPeakRam = 0;
};

/** Draws FWWNSPerfData: a dark panel with coloured text and a frame-time graph. */
class SWWNSPerfOverlay : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SWWNSPerfOverlay) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs, TSharedRef<FWWNSPerfData> InData);

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
    virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
    FSlateFontInfo GetFont() const;
    float GetScale() const;
    float MeasureLine(const FWWNSPerfLine& Line, const FSlateFontInfo& Font) const;

    TSharedPtr<FWWNSPerfData> Data;
};
