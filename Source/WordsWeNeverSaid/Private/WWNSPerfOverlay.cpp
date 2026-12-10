#include "WWNSPerfOverlay.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "RenderTimer.h"
#include "RenderUtils.h"
#include "RHIStats.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "WWNSHardwareMonitor.h"
#include "WWNSLog.h"

TAutoConsoleVariable<int32> CVarWWNSPerfOverlay(
    TEXT("wwns.PerfOverlay"), 0,
    TEXT("Performance overlay: 0 off, 1 compact, 2 full. F3 cycles it. Not available in Shipping builds."));

TAutoConsoleVariable<int32> CVarWWNSPerfOverlayCorner(
    TEXT("wwns.PerfOverlay.Corner"), 0,
    TEXT("Performance overlay corner: 0 top left, 1 top right, 2 bottom left, 3 bottom right."));

TAutoConsoleVariable<float> CVarWWNSPerfOverlayScale(
    TEXT("wwns.PerfOverlay.Scale"), 1.0f,
    TEXT("Performance overlay text size multiplier (0.5 to 3)."));

namespace WWNSPerf
{
    const FLinearColor Label(0.62f, 0.62f, 0.66f);
    const FLinearColor Value(0.95f, 0.95f, 0.95f);
    const FLinearColor Dim(0.48f, 0.48f, 0.52f);
    const FLinearColor Good(0.45f, 0.95f, 0.45f);
    const FLinearColor Warn(1.0f, 0.82f, 0.3f);
    const FLinearColor Bad(1.0f, 0.38f, 0.33f);
    const FLinearColor GpuLine(1.0f, 0.62f, 0.25f);

    /** A frame longer than this is counted as a hitch (three missed frames at 60 FPS). */
    constexpr float HitchMs = 50.0f;
    /** How often the text and hardware values refresh. */
    constexpr double TextInterval = 0.25;
    constexpr double HardwareInterval = 0.5;

    FLinearColor FpsColor(float Fps)
    {
        return Fps >= 59.0f ? Good : (Fps >= 29.0f ? Warn : Bad);
    }

    FString Gb(double Bytes)
    {
        return FString::Printf(TEXT("%.1f"), Bytes / (1024.0 * 1024.0 * 1024.0));
    }

    float Smooth(float Previous, float Raw)
    {
        return Previous <= 0.0f ? Raw : 0.9f * Previous + 0.1f * Raw;
    }

    int32 CVarInt(const TCHAR* Name, int32 Default = 0)
    {
        const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
        return Var ? Var->GetInt() : Default;
    }

    float CVarFloat(const TCHAR* Name, float Default = 0.0f)
    {
        const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
        return Var ? Var->GetFloat() : Default;
    }

    void Add(FWWNSPerfLine& Line, const FString& Text, const FLinearColor& Color)
    {
        Line.Add({ Text, Color });
    }
}

// ---------------------------------------------------------------------------------------
// FWWNSPerfData
// ---------------------------------------------------------------------------------------

FWWNSPerfData::FWWNSPerfData()
{
    FrameGraph.Init(0.0f, GraphSamples);
    GpuGraph.Init(0.0f, GraphSamples);
    LongHistory.Init(0.0f, LongSamples);
    Hardware = MakeUnique<FWWNSHardwareMonitor>();
}

FWWNSPerfData::~FWWNSPerfData() = default;

void FWWNSPerfData::BeginSegment(const FString& MapName)
{
    SegmentMap = MapName;
    SegmentStart = FPlatformTime::Seconds();
    SegmentFrames = 0;
    SegmentFrameMsSum = 0.0;
    SegmentWorstMs = 0.0f;
    SegmentHitches = 0;
    LastHitchTime = -1.0;
    SegmentMaxGpuTemp = -1.0f;
    SegmentPeakVram = -1;
    SegmentPeakRam = 0;
    LongCount = 0;
    LongHead = 0;
    FramesToSkip = 3; // the load itself and the first frames after it
}

FString FWWNSPerfData::GetSegmentSummary() const
{
    const double Seconds = FPlatformTime::Seconds() - SegmentStart;
    const double AvgMs = SegmentFrames > 0 ? SegmentFrameMsSum / SegmentFrames : 0.0;
    FString Summary = FString::Printf(TEXT("%s: %d:%02d played, avg %.1f FPS (%.2f ms), worst frame %.0f ms, %d hitches (>%.0f ms)"),
        SegmentMap.IsEmpty() ? TEXT("(no map)") : *SegmentMap,
        static_cast<int32>(Seconds) / 60, static_cast<int32>(Seconds) % 60,
        AvgMs > 0.0 ? 1000.0 / AvgMs : 0.0, AvgMs, SegmentWorstMs, SegmentHitches, WWNSPerf::HitchMs);
    if (SegmentPeakVram >= 0)
    {
        Summary += FString::Printf(TEXT(", peak VRAM %s GB"), *WWNSPerf::Gb(SegmentPeakVram));
    }
    if (SegmentMaxGpuTemp >= 0.0f)
    {
        Summary += FString::Printf(TEXT(", peak GPU %.0f C"), SegmentMaxGpuTemp);
    }
    Summary += FString::Printf(TEXT(", peak game RAM %s GB"), *WWNSPerf::Gb(SegmentPeakRam));
    return Summary;
}

void FWWNSPerfData::Tick(UGameInstance* GameInstance)
{
    const double Now = FPlatformTime::Seconds();
    const float RawFrameMs = LastTime > 0.0 ? static_cast<float>((Now - LastTime) * 1000.0) : 0.0f;
    LastTime = Now;
    if (RawFrameMs <= 0.0f)
    {
        return;
    }

    // Same sources as "stat unit". They describe the last completed frame.
    const float RawGameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
    const float RawRenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
    const float RawRhiMs = FPlatformTime::ToMilliseconds(GRHIThreadTime);
    const float RawGpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));

    FrameMs = WWNSPerf::Smooth(FrameMs, RawFrameMs);
    GameMs = WWNSPerf::Smooth(GameMs, RawGameMs);
    RenderMs = WWNSPerf::Smooth(RenderMs, RawRenderMs);
    RhiMs = WWNSPerf::Smooth(RhiMs, RawRhiMs);
    GpuMs = WWNSPerf::Smooth(GpuMs, RawGpuMs);

    FrameGraph[GraphHead] = RawFrameMs;
    GpuGraph[GraphHead] = RawGpuMs;
    GraphHead = (GraphHead + 1) % GraphSamples;

    if (FramesToSkip > 0)
    {
        --FramesToSkip;
    }
    else
    {
        LongHistory[LongHead] = RawFrameMs;
        LongHead = (LongHead + 1) % LongSamples;
        LongCount = FMath::Min(LongCount + 1, LongSamples);

        ++SegmentFrames;
        SegmentFrameMsSum += RawFrameMs;
        SegmentWorstMs = FMath::Max(SegmentWorstMs, RawFrameMs);
        if (RawFrameMs > WWNSPerf::HitchMs)
        {
            ++SegmentHitches;
            LastHitchTime = Now;
        }
    }

    if (Now - LastHardwareTime >= WWNSPerf::HardwareInterval)
    {
        LastHardwareTime = Now;
        Hardware->Sample();
        CpuPercent = FPlatformTime::GetCPUTime().CPUTimePct; // share of all logical cores
        SegmentMaxGpuTemp = FMath::Max(SegmentMaxGpuTemp, Hardware->GpuTemperature);
        SegmentPeakVram = FMath::Max(SegmentPeakVram, Hardware->VramUsed);
        SegmentPeakRam = FMath::Max<uint64>(SegmentPeakRam, FPlatformMemory::GetStats().UsedPhysical);
    }

    if (Mode > 0 && Now - LastTextTime >= WWNSPerf::TextInterval)
    {
        LastTextTime = Now;
        RebuildText(GameInstance);
    }
}

void FWWNSPerfData::RebuildText(UGameInstance* GameInstance)
{
    using namespace WWNSPerf;

    const float Fps = FrameMs > 0.0f ? 1000.0f / FrameMs : 0.0f;

    // Average FPS and 1% low over the long history.
    float AvgFps = 0.0f, LowFps = 0.0f;
    if (LongCount > 0)
    {
        TArray<float> Sorted(LongHistory.GetData(), LongCount);
        double Sum = 0.0;
        for (float Ms : Sorted)
        {
            Sum += Ms;
        }
        AvgFps = static_cast<float>(1000.0 * LongCount / Sum);
        Sorted.Sort(TGreater<float>());
        const int32 Worst = FMath::Max(1, LongCount / 100);
        double WorstSum = 0.0;
        for (int32 i = 0; i < Worst; ++i)
        {
            WorstSum += Sorted[i];
        }
        LowFps = static_cast<float>(1000.0 * Worst / WorstSum);
    }

    // What limits the frame rate.
    FString Bound;
    const float CpuMax = FMath::Max3(GameMs, RenderMs, RhiMs);
    if (FMath::Max(CpuMax, GpuMs) < FrameMs * 0.8f)
    {
        Bound = TEXT("capped (V-Sync / frame limit)");
    }
    else if (GpuMs >= CpuMax)
    {
        Bound = TEXT("GPU bound");
    }
    else if (GameMs >= RenderMs && GameMs >= RhiMs)
    {
        Bound = TEXT("game thread bound");
    }
    else
    {
        Bound = RenderMs >= RhiMs ? TEXT("render thread bound") : TEXT("RHI thread bound");
    }

    const FWWNSHardwareMonitor& Hw = *Hardware;
    const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
    const float GpuFramePercent = FrameMs > 0.0f ? FMath::Min(100.0f, 100.0f * GpuMs / FrameMs) : 0.0f;
    const float GpuPercent = Hw.GpuUtilization >= 0.0f ? Hw.GpuUtilization : GpuFramePercent;

    // Compact: a single line.
    CompactLine.Reset();
    Add(CompactLine, FString::Printf(TEXT("%.0f FPS"), Fps), FpsColor(Fps));
    Add(CompactLine, FString::Printf(TEXT("  %.1f ms"), FrameMs), Value);
    Add(CompactLine, TEXT("  GPU "), Label);
    Add(CompactLine, FString::Printf(TEXT("%.0f%%"), GpuPercent), Value);
    Add(CompactLine, TEXT("  CPU "), Label);
    Add(CompactLine, FString::Printf(TEXT("%.0f%%"), CpuPercent), Value);
    Add(CompactLine, TEXT("  ") + Bound, Warn);

    Lines.Reset();
    auto NewLine = [this]() -> FWWNSPerfLine& { return Lines.AddDefaulted_GetRef(); };

    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("PERFORMANCE"), Value);
        Add(L, FString::Printf(TEXT("  %s build  ·  F3: compact / off"), LexToString(FApp::GetBuildConfiguration())), Dim);
    }
    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("FPS    "), Label);
        Add(L, FString::Printf(TEXT("%.0f"), Fps), FpsColor(Fps));
        Add(L, TEXT("   avg "), Label);
        Add(L, FString::Printf(TEXT("%.0f"), AvgFps), FpsColor(AvgFps));
        Add(L, TEXT("   1% low "), Label);
        Add(L, FString::Printf(TEXT("%.0f"), LowFps), FpsColor(LowFps));
        Add(L, TEXT("   hitches "), Label);
        Add(L, FString::Printf(TEXT("%d"), SegmentHitches), SegmentHitches > 0 ? Warn : Value);
        if (LastHitchTime > 0.0)
        {
            Add(L, FString::Printf(TEXT(" (last %.0fs ago)"), FPlatformTime::Seconds() - LastHitchTime), Dim);
        }
    }
    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("Frame  "), Label);
        Add(L, FString::Printf(TEXT("%5.2f ms"), FrameMs), Value);
        Add(L, TEXT("   game "), Label);
        Add(L, FString::Printf(TEXT("%.2f"), GameMs), GameMs >= CpuMax && Bound.StartsWith(TEXT("game")) ? Warn : Value);
        Add(L, TEXT("  render "), Label);
        Add(L, FString::Printf(TEXT("%.2f"), RenderMs), Bound.StartsWith(TEXT("render")) ? Warn : Value);
        Add(L, TEXT("  RHI "), Label);
        Add(L, FString::Printf(TEXT("%.2f"), RhiMs), Bound.StartsWith(TEXT("RHI")) ? Warn : Value);
        Add(L, TEXT("  GPU "), Label);
        Add(L, FString::Printf(TEXT("%.2f"), GpuMs), Bound.StartsWith(TEXT("GPU")) ? Warn : GpuLine);
    }
    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("Limit  "), Label);
        Add(L, Bound, Warn);
    }
    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("CPU    "), Label);
        Add(L, FString::Printf(TEXT("%.0f%%"), CpuPercent), Value);
        Add(L, FString::Printf(TEXT(" of %d threads"), FPlatformMisc::NumberOfCoresIncludingHyperthreads()), Dim);
        Add(L, TEXT("   RAM game "), Label);
        Add(L, Gb(Memory.UsedPhysical) + TEXT(" GB"), Value);
        Add(L, TEXT("  system "), Label);
        Add(L, FString::Printf(TEXT("%s / %s GB"), *Gb(Memory.TotalPhysical - Memory.AvailablePhysical), *Gb(Memory.TotalPhysical)), Value);
    }
    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("GPU    "), Label);
        if (Hw.GpuUtilization >= 0.0f)
        {
            Add(L, FString::Printf(TEXT("%.0f%%"), Hw.GpuUtilization), Hw.GpuUtilization >= 95.0f ? Warn : Value);
        }
        else
        {
            Add(L, FString::Printf(TEXT("~%.0f%% of frame"), GpuFramePercent), Value);
        }
        if (Hw.VramUsed >= 0)
        {
            Add(L, TEXT("   VRAM "), Label);
            const bool bVramHigh = Hw.VramTotal > 0 && Hw.VramUsed > Hw.VramTotal * 0.9;
            Add(L, FString::Printf(TEXT("%s / %s GB"), *Gb(Hw.VramUsed), *Gb(Hw.VramTotal)), bVramHigh ? Bad : Value);
        }
        if (Hw.GpuTemperature >= 0.0f)
        {
            Add(L, FString::Printf(TEXT("   %.0f°C"), Hw.GpuTemperature), Hw.GpuTemperature >= 87.0f ? Bad : (Hw.GpuTemperature >= 80.0f ? Warn : Value));
        }
        if (Hw.GpuClockMHz >= 0)
        {
            Add(L, FString::Printf(TEXT("   %d MHz"), Hw.GpuClockMHz), Value);
        }
        if (Hw.GpuPowerWatts >= 0.0f)
        {
            Add(L, FString::Printf(TEXT("   %.0f W"), Hw.GpuPowerWatts), Value);
        }
        if (Hw.GetSource().IsEmpty())
        {
            Add(L, TEXT("   (no driver stats)"), Dim);
        }
    }
    {
        FWWNSPerfLine& L = NewLine();
        Add(L, TEXT("Draws  "), Label);
        Add(L, FText::AsNumber(GNumDrawCallsRHI[0]).ToString(), Value);
        Add(L, TEXT("   primitives "), Label);
        const int32 Prims = GNumPrimitivesDrawnRHI[0];
        Add(L, Prims >= 1000000 ? FString::Printf(TEXT("%.2f M"), Prims / 1e6) : FText::AsNumber(Prims).ToString(), Value);
    }
    {
        // Rendering settings in effect.
        FWWNSPerfLine& L = NewLine();
        FIntPoint Size(0, 0);
        if (UGameViewportClient* Viewport = GameInstance ? GameInstance->GetGameViewportClient() : nullptr)
        {
            if (Viewport->Viewport)
            {
                Size = Viewport->Viewport->GetSizeXY();
            }
        }
        const float ScreenPercentage = CVarFloat(TEXT("r.ScreenPercentage"), 100.0f);
        static const TCHAR* AaNames[] = { TEXT("no AA"), TEXT("FXAA"), TEXT("TAA"), TEXT("MSAA"), TEXT("TSR"), TEXT("SMAA") };
        const int32 Aa = CVarInt(TEXT("r.AntiAliasingMethod"), 4);
        const int32 Gi = CVarInt(TEXT("r.DynamicGlobalIlluminationMethod"));
        const bool bHwrt = IsRayTracingEnabled() && CVarInt(TEXT("r.Lumen.HardwareRayTracing")) != 0;
        static const TCHAR* Presets[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") };
        const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
        const int32 Preset = Settings ? Settings->GetOverallScalabilityLevel() : -1;
        const float FrameLimit = Settings ? Settings->GetFrameRateLimit() : 0.0f;

        Add(L, TEXT("Render "), Label);
        Add(L, FString::Printf(TEXT("%dx%d"), Size.X, Size.Y), Value);
        Add(L, ScreenPercentage > 0.0f ? FString::Printf(TEXT(" @ %.0f%%"), ScreenPercentage) : FString(TEXT(" @ auto")), Value);
        Add(L, FString::Printf(TEXT("  %s"), Aa >= 0 && Aa < UE_ARRAY_COUNT(AaNames) ? AaNames[Aa] : TEXT("?")), Value);
        Add(L, Gi == 1 ? (bHwrt ? TEXT("  Lumen HW RT") : TEXT("  Lumen SW")) : (Gi == 2 ? TEXT("  SSGI") : TEXT("  no GI")), Value);
        Add(L, FString::Printf(TEXT("  %s"), Preset >= 0 && Preset < UE_ARRAY_COUNT(Presets) ? Presets[Preset] : TEXT("Custom")), Value);
        Add(L, Settings && Settings->IsVSyncEnabled() ? TEXT("  V-Sync") : TEXT("  no V-Sync"), Value);
        Add(L, FrameLimit > 0.0f ? FString::Printf(TEXT("  cap %.0f"), FrameLimit) : FString(TEXT("  no cap")), Value);
    }
    {
        const FString ShaderPlatform = FDataDrivenShaderPlatformInfo::GetName(GMaxRHIShaderPlatform).ToString();
        Add(NewLine(), FString::Printf(TEXT("%s  ·  %s %s"), *GRHIAdapterName, GDynamicRHI ? GDynamicRHI->GetName() : TEXT("?"), *ShaderPlatform), Dim);
        Add(NewLine(), FPlatformMisc::GetCPUBrand().TrimStartAndEnd(), Dim);
    }
    {
        FWWNSPerfLine& L = NewLine();
        const double OnMap = FPlatformTime::Seconds() - SegmentStart;
        FString Where = SegmentMap;
        const APlayerController* PC = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;
        if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr)
        {
            const FVector P = Pawn->GetActorLocation();
            Where += FString::Printf(TEXT("  ·  pos %.0f, %.0f, %.0f"), P.X, P.Y, P.Z);
        }
        Where += FString::Printf(TEXT("  ·  %d:%02d on map"), static_cast<int32>(OnMap) / 60, static_cast<int32>(OnMap) % 60);
        Add(L, Where, Dim);
    }
}

// ---------------------------------------------------------------------------------------
// SWWNSPerfOverlay
// ---------------------------------------------------------------------------------------

void SWWNSPerfOverlay::Construct(const FArguments& InArgs, TSharedRef<FWWNSPerfData> InData)
{
    Data = InData;
    SetCanTick(false);
    ForceVolatile(true); // redrawn every frame
    SetVisibility(EVisibility::HitTestInvisible);
}

float SWWNSPerfOverlay::GetScale() const
{
    return FMath::Clamp(CVarWWNSPerfOverlayScale.GetValueOnGameThread(), 0.5f, 3.0f);
}

FSlateFontInfo SWWNSPerfOverlay::GetFont() const
{
    return FCoreStyle::GetDefaultFontStyle("Mono", FMath::RoundToInt(10.0f * GetScale()));
}

float SWWNSPerfOverlay::MeasureLine(const FWWNSPerfLine& Line, const FSlateFontInfo& Font) const
{
    const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    float Width = 0.0f;
    for (const FWWNSPerfSegment& Segment : Line)
    {
        Width += static_cast<float>(Measure->Measure(Segment.Text, Font).X);
    }
    return Width;
}

FVector2D SWWNSPerfOverlay::ComputeDesiredSize(float) const
{
    if (!Data.IsValid() || Data->Mode == 0 || !FSlateApplication::IsInitialized())
    {
        return FVector2D::ZeroVector;
    }
    const FSlateFontInfo Font = GetFont();
    const float Scale = GetScale();
    const float Pad = 8.0f * Scale;
    const float LineHeight = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->GetMaxCharacterHeight(Font);

    if (Data->Mode == 1)
    {
        return FVector2D(MeasureLine(Data->CompactLine, Font) + 2 * Pad, LineHeight + 2 * Pad);
    }
    float Width = 0.0f;
    for (const FWWNSPerfLine& Line : Data->Lines)
    {
        Width = FMath::Max(Width, MeasureLine(Line, Font));
    }
    const float GraphHeight = 64.0f * Scale;
    return FVector2D(FMath::Max(Width, 360.0f * Scale) + 2 * Pad, Data->Lines.Num() * LineHeight + GraphHeight + 3 * Pad);
}

int32 SWWNSPerfOverlay::OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
    FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle&, bool) const
{
    if (!Data.IsValid() || Data->Mode == 0)
    {
        return LayerId;
    }

    const FSlateFontInfo Font = GetFont();
    const float Scale = GetScale();
    const float Pad = 8.0f * Scale;
    const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const float LineHeight = Measure->GetMaxCharacterHeight(Font);
    const FVector2f Size(Geometry.GetLocalSize());
    const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

    // Panel.
    FSlateDrawElement::MakeBox(Out, LayerId, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform()),
        White, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.72f));

    auto DrawLine = [&](const FWWNSPerfLine& Line, float Y)
    {
        float X = Pad;
        for (const FWWNSPerfSegment& Segment : Line)
        {
            const FVector2f TextSize(Measure->Measure(Segment.Text, Font));
            FSlateDrawElement::MakeText(Out, LayerId + 1,
                Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(FVector2f(X, Y))),
                Segment.Text, Font, ESlateDrawEffect::None, Segment.Color);
            X += TextSize.X;
        }
    };

    if (Data->Mode == 1)
    {
        DrawLine(Data->CompactLine, Pad);
        return LayerId + 1;
    }

    float Y = Pad;
    for (const FWWNSPerfLine& Line : Data->Lines)
    {
        DrawLine(Line, Y);
        Y += LineHeight;
    }

    // Frame-time graph: frame (white) and GPU (orange), oldest on the left.
    const float GraphTop = Y + Pad;
    const float GraphHeight = 64.0f * Scale;
    const float GraphWidth = Size.X - 2 * Pad;
    FSlateDrawElement::MakeBox(Out, LayerId + 1,
        Geometry.ToPaintGeometry(FVector2f(GraphWidth, GraphHeight), FSlateLayoutTransform(FVector2f(Pad, GraphTop))),
        White, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.05f));

    float Peak = 0.0f;
    for (float Ms : Data->FrameGraph)
    {
        Peak = FMath::Max(Peak, Ms);
    }
    // Scale to the recent frames so a fast, steady frame rate is not a flat line; guides
    // that fall outside the scale are not drawn.
    const float MaxMs = FMath::Clamp(Peak * 1.5f, 20.0f, 120.0f);
    auto ToY = [&](float Ms) { return GraphTop + GraphHeight * (1.0f - FMath::Min(Ms / MaxMs, 1.0f)); };

    // Guides at 60 and 30 FPS.
    const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Mono", FMath::RoundToInt(8.0f * Scale));
    for (const TPair<float, const TCHAR*>& Guide : { TPair<float, const TCHAR*>(1000.0f / 60.0f, TEXT("60")), TPair<float, const TCHAR*>(1000.0f / 30.0f, TEXT("30")) })
    {
        if (Guide.Key > MaxMs)
        {
            continue;
        }
        const float GY = ToY(Guide.Key);
        TArray<FVector2f> GuidePoints = { FVector2f(Pad, GY), FVector2f(Pad + GraphWidth, GY) };
        FSlateDrawElement::MakeLines(Out, LayerId + 1, Geometry.ToPaintGeometry(), MoveTemp(GuidePoints),
            ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.18f), false, 1.0f);
        const FString GuideLabel = Guide.Value;
        const FVector2f LabelSize(Measure->Measure(GuideLabel, SmallFont));
        FSlateDrawElement::MakeText(Out, LayerId + 2,
            Geometry.ToPaintGeometry(LabelSize, FSlateLayoutTransform(FVector2f(Pad + GraphWidth - LabelSize.X - 2.0f, GY - LabelSize.Y))),
            GuideLabel, SmallFont, ESlateDrawEffect::None, WWNSPerf::Dim);
    }

    const int32 N = FWWNSPerfData::GraphSamples;
    auto Plot = [&](const TArray<float>& Samples, const FLinearColor& Color)
    {
        TArray<FVector2f> Points;
        Points.Reserve(N);
        for (int32 i = 0; i < N; ++i)
        {
            const float Ms = Samples[(Data->GraphHead + i) % N];
            Points.Add(FVector2f(Pad + GraphWidth * i / (N - 1), ToY(Ms)));
        }
        FSlateDrawElement::MakeLines(Out, LayerId + 2, Geometry.ToPaintGeometry(), MoveTemp(Points),
            ESlateDrawEffect::None, Color, true, 1.5f * Scale);
    };
    Plot(Data->GpuGraph, WWNSPerf::GpuLine);
    Plot(Data->FrameGraph, WWNSPerf::Value);

    // Legend, top left of the graph.
    float LegendX = Pad + 4.0f;
    for (const TPair<const TCHAR*, FLinearColor>& Entry : { TPair<const TCHAR*, FLinearColor>(TEXT("frame ms  "), WWNSPerf::Value), TPair<const TCHAR*, FLinearColor>(TEXT("GPU ms"), WWNSPerf::GpuLine) })
    {
        const FString Text = Entry.Key;
        const FVector2f TextSize(Measure->Measure(Text, SmallFont));
        FSlateDrawElement::MakeText(Out, LayerId + 3,
            Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(FVector2f(LegendX, GraphTop + 2.0f))),
            Text, SmallFont, ESlateDrawEffect::None, Entry.Value);
        LegendX += TextSize.X;
    }

    return LayerId + 3;
}
