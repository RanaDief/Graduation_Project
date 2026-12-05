#include "WWNSEmotionalPressureSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryEchoDataAsset.h"
#include "MemoryEchoSubsystem.h"
#include "Rendering/DrawElements.h"
#include "SaveCoordinationSubsystem.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "WWNSLog.h"
#include "WWNSPressureSettings.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SViewport.h"

namespace
{
    constexpr float CollapseFallbackSeconds = 5.0f;
    constexpr int32 CurtainZOrder = 20000;

    const FName LevelStartSource(TEXT("LevelStart"));
    const FName ResetSource(TEXT("Reset"));
    const FName CollapseSource(TEXT("CollapseRecovery"));

    bool GPressureDebugDisplay = false;
    constexpr uint64 DebugMessageKey = 0x57574E5350524553ull;

    const TCHAR* StageName(EWWNSPressureStage InStage)
    {
        switch (InStage)
        {
        case EWWNSPressureStage::Low:     return TEXT("Low");
        case EWWNSPressureStage::Medium:  return TEXT("Medium");
        case EWWNSPressureStage::High:    return TEXT("High");
        case EWWNSPressureStage::Maximum: return TEXT("Maximum");
        }
        return TEXT("?");
    }

    APlayerCameraManager* GetCameraManager(const UGameInstance* GameInstance)
    {
        UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
        return World ? UGameplayStatics::GetPlayerCameraManager(World, 0) : nullptr;
    }

    class SWWNSCollapseCurtain : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SWWNSCollapseCurtain) {}
            SLATE_ATTRIBUTE(float, Alpha)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            Alpha = InArgs._Alpha;
            SetVisibility(EVisibility::Visible);
            SetCanTick(false);
        }

        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(16.0, 16.0); }

        virtual bool SupportsKeyboardFocus() const override { return true; }

        virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
        virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
        virtual FReply OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
        virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
        virtual FReply OnTouchStarted(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
        virtual FReply OnTouchEnded(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }

        virtual FNavigationReply OnNavigation(const FGeometry&, const FNavigationEvent&) override { return FNavigationReply::Stop(); }

        virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
            FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
        {
            const float Opacity = FMath::Clamp(Alpha.Get(1.0f), 0.0f, 1.0f);
            if (Opacity > 0.0f)
            {
                FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"),
                    ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, Opacity));
            }
            return Layer;
        }

    private:
        TAttribute<float> Alpha;
    };
}

void UWWNSEmotionalPressureSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (UMemoryEchoSubsystem* Memories = Collection.InitializeDependency<UMemoryEchoSubsystem>())
    {
        Memories->OnMemoryPressureChange.AddDynamic(this, &UWWNSEmotionalPressureSubsystem::HandleMemoryPressure);
    }
    Collection.InitializeDependency<USaveCoordinationSubsystem>();

    WorldInitializedHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(
        this, &UWWNSEmotionalPressureSubsystem::HandleWorldActorsInitialized);
}

void UWWNSEmotionalPressureSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldInitializedActors.Remove(WorldInitializedHandle);
    if (UMemoryEchoSubsystem* Memories = GetGameInstance()->GetSubsystem<UMemoryEchoSubsystem>())
    {
        Memories->OnMemoryPressureChange.RemoveAll(this);
    }
    ClearCollapse(false);
    HideCurtain();
    Super::Deinitialize();
}

EWWNSPressureStage UWWNSEmotionalPressureSubsystem::GetStageForPressure(float Value)
{
    const UWWNSPressureSettings* Settings = UWWNSPressureSettings::Get();
    if (Value >= MaxPressure - KINDA_SMALL_NUMBER)
    {
        return EWWNSPressureStage::Maximum;
    }
    if (Value >= Settings->HighThreshold)
    {
        return EWWNSPressureStage::High;
    }
    if (Value >= Settings->MediumThreshold)
    {
        return EWWNSPressureStage::Medium;
    }
    return EWWNSPressureStage::Low;
}

void UWWNSEmotionalPressureSubsystem::AddPressure(float Amount, FName Source)
{
    ApplyPressure(Pressure + Amount, Source);
}

void UWWNSEmotionalPressureSubsystem::ReducePressure(float Amount, FName Source)
{
    ApplyPressure(Pressure - FMath::Abs(Amount), Source);
}

void UWWNSEmotionalPressureSubsystem::SetPressure(float NewPressure, FName Source)
{
    ApplyPressure(NewPressure, Source);
}

void UWWNSEmotionalPressureSubsystem::ResetPressure()
{
    ClearCollapse(true);
    ApplyPressure(0.0f, ResetSource);
}

void UWWNSEmotionalPressureSubsystem::ApplyPressure(float NewPressure, FName Source)
{
    if (bCollapsing)
    {
        UE_LOG(LogWWNSPressure, Verbose, TEXT("Ignored pressure change from '%s': collapsing."), *Source.ToString());
        return;
    }

    NewPressure = FMath::Clamp(NewPressure, 0.0f, MaxPressure);
    if (FMath::IsNearlyEqual(NewPressure, Pressure))
    {
        return;
    }

    const float OldPressure = Pressure;
    const EWWNSPressureStage OldStage = Stage;
    Pressure = NewPressure;
    Stage = GetStageForPressure(Pressure);

    UE_LOG(LogWWNSPressure, Log, TEXT("Pressure %.1f -> %.1f (%s)."),
        OldPressure, Pressure, Source.IsNone() ? TEXT("no source") : *Source.ToString());
    UpdateDebugDisplay();
    OnPressureChanged.Broadcast(Pressure, OldPressure, Source);

    if (Stage != OldStage && Stage == GetStageForPressure(Pressure))
    {
        UE_LOG(LogWWNSPressure, Log, TEXT("Pressure stage %s -> %s."), StageName(OldStage), StageName(Stage));
        OnPressureThresholdReached.Broadcast(Stage, OldStage);

        if (Stage == EWWNSPressureStage::Maximum)
        {
            OnPressureCritical.Broadcast();
            if (UWWNSPressureSettings::Get()->bReturnToCheckpointAtMaximum)
            {
                BeginCollapse();
            }
        }
    }
}

void UWWNSEmotionalPressureSubsystem::HandleMemoryPressure(UMemoryEchoDataAsset* Memory, float PressureDelta)
{
    AddPressure(PressureDelta, Memory ? Memory->MemoryID : NAME_None);
}

void UWWNSEmotionalPressureSubsystem::HandleWorldActorsInitialized(const FActorsInitializedParams& Params)
{
    const UWorld* World = Params.World;
    if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
    {
        return;
    }

    ClearCollapse(false);
    ApplyPressure(0.0f, LevelStartSource);
    UpdateDebugDisplay();
}

void UWWNSEmotionalPressureSubsystem::BeginCollapse()
{
    if (bCollapsing)
    {
        return;
    }
    bCollapsing = true;

    const float FadeSeconds = UWWNSPressureSettings::Get()->CollapseFadeSeconds;
    UE_LOG(LogWWNSPressure, Log, TEXT("Maximum pressure: fading out for %.1fs, then returning to the last checkpoint."), FadeSeconds);

    const UWorld* World = GetGameInstance()->GetWorld();
    CollapseStartSeconds = World ? World->GetTimeSeconds() : 0.0;
    CollapseFadeSeconds = FadeSeconds;
    bCollapseFadeDone = false;

    if (APlayerCameraManager* Camera = GetCameraManager(GetGameInstance()))
    {
        Camera->StartCameraFade(0.0f, 1.0f, FadeSeconds, FLinearColor::Black, true, true);
    }
    FreezePlayer();
    ShowCurtain();

    UGameInstance* GameInstance = GetGameInstance();
    if (FadeSeconds > 0.0f)
    {
        GameInstance->GetTimerManager().SetTimer(CollapseTimer,
            FTimerDelegate::CreateUObject(this, &UWWNSEmotionalPressureSubsystem::FinishCollapse), FadeSeconds, false);
    }
    else
    {
        GameInstance->GetTimerManager().SetTimerForNextTick(
            FTimerDelegate::CreateUObject(this, &UWWNSEmotionalPressureSubsystem::FinishCollapse));
    }
    UpdateDebugDisplay();
}

void UWWNSEmotionalPressureSubsystem::FinishCollapse()
{
    if (!bCollapsing)
    {
        return;
    }
    bCollapseFadeDone = true;

    if (USaveCoordinationSubsystem* Save = GetGameInstance()->GetSubsystem<USaveCoordinationSubsystem>())
    {
        Save->ReturnToCheckpoint();
    }

    GetGameInstance()->GetTimerManager().SetTimer(CollapseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        if (bCollapsing)
        {
            UE_LOG(LogWWNSPressure, Warning, TEXT("Maximum pressure: the checkpoint did not reload; recovering in place."));
            ClearCollapse(true);
            ApplyPressure(0.0f, CollapseSource);
        }
    }), CollapseFallbackSeconds, false);
}

void UWWNSEmotionalPressureSubsystem::ClearCollapse(bool bClearFade)
{
    if (UGameInstance* GameInstance = GetGameInstance())
    {
        GameInstance->GetTimerManager().ClearTimer(CollapseTimer);
    }
    if (!bCollapsing)
    {
        return;
    }
    bCollapsing = false;
    ReleasePlayer();
    HideCurtain();
    if (bClearFade)
    {
        if (APlayerCameraManager* Camera = GetCameraManager(GetGameInstance()))
        {
            Camera->StopCameraFade();
        }
    }
}

void UWWNSEmotionalPressureSubsystem::FreezePlayer()
{
    UWorld* World = GetGameInstance()->GetWorld();
    APlayerController* Controller = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
    if (!Controller)
    {
        return;
    }

    FrozenController = Controller;
    Controller->DisableInput(Controller);
    if (APawn* Pawn = Controller->GetPawn())
    {
        Pawn->DisableInput(Controller);
    }

    AHUD* HUD = Controller->GetHUD();
    if (HUD && HUD->bShowHUD)
    {
        HUD->bShowHUD = false;
        HiddenHUD = HUD;
    }
}

void UWWNSEmotionalPressureSubsystem::ReleasePlayer()
{
    if (APlayerController* Controller = FrozenController.Get())
    {
        Controller->EnableInput(Controller);
        if (APawn* Pawn = Controller->GetPawn())
        {
            Pawn->EnableInput(Controller);
        }
    }
    if (AHUD* HUD = HiddenHUD.Get())
    {
        HUD->bShowHUD = true;
    }
    FrozenController.Reset();
    HiddenHUD.Reset();
}

void UWWNSEmotionalPressureSubsystem::ShowCurtain()
{
    UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
    if (!Viewport || !FSlateApplication::IsInitialized())
    {
        return;
    }

    HideCurtain();

    TWeakObjectPtr<const UWWNSEmotionalPressureSubsystem> WeakThis(this);
    Curtain = SNew(SWWNSCollapseCurtain)
        .Alpha_Lambda([WeakThis]()
        {
            return WeakThis.IsValid() ? WeakThis->GetCurtainAlpha() : 1.0f;
        });
    Viewport->AddViewportWidgetContent(Curtain.ToSharedRef(), CurtainZOrder);
    CurtainViewport = Viewport;

    FSlateApplication& Slate = FSlateApplication::Get();
    const TSharedPtr<SViewport> ViewportWidget = Viewport->GetGameViewportWidget();
    if (ViewportWidget.IsValid() && ViewportWidget->HasAnyUserFocusOrFocusedDescendants())
    {
        FocusBeforeCurtain = Slate.GetKeyboardFocusedWidget();
        Slate.SetKeyboardFocus(Curtain, EFocusCause::SetDirectly);
    }
}

void UWWNSEmotionalPressureSubsystem::HideCurtain()
{
    if (!Curtain.IsValid())
    {
        return;
    }

    const TSharedPtr<SWidget> OldCurtain = Curtain;
    const TSharedPtr<SWidget> OldFocus = FocusBeforeCurtain.Pin();
    UGameViewportClient* Viewport = CurtainViewport.Get();
    Curtain.Reset();
    FocusBeforeCurtain.Reset();
    CurtainViewport.Reset();

    const bool bSlateReady = FSlateApplication::IsInitialized();
    const bool bHadFocus = bSlateReady && OldCurtain->HasAnyUserFocus().IsSet();
    if (Viewport)
    {
        Viewport->RemoveViewportWidgetContent(OldCurtain.ToSharedRef());
    }
    if (!bHadFocus)
    {
        return;
    }

    FSlateApplication& Slate = FSlateApplication::Get();
    if (OldFocus.IsValid() && Slate.SetKeyboardFocus(OldFocus, EFocusCause::SetDirectly))
    {
        return;
    }
    const TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
    if (ViewportWidget.IsValid())
    {
        Slate.SetKeyboardFocus(ViewportWidget, EFocusCause::SetDirectly);
    }
}

float UWWNSEmotionalPressureSubsystem::GetCurtainAlpha() const
{
    if (!bCollapsing)
    {
        return 0.0f;
    }
    const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (bCollapseFadeDone || CollapseFadeSeconds <= 0.0f || !World)
    {
        return 1.0f;
    }
    return FMath::Clamp(static_cast<float>((World->GetTimeSeconds() - CollapseStartSeconds) / CollapseFadeSeconds), 0.0f, 1.0f);
}

void UWWNSEmotionalPressureSubsystem::UpdateDebugDisplay() const
{
#if !UE_BUILD_SHIPPING
    if (!GEngine)
    {
        return;
    }
    if (!GPressureDebugDisplay)
    {
        GEngine->RemoveOnScreenDebugMessage(DebugMessageKey);
        return;
    }
    static const FColor StageColors[] = { FColor::Green, FColor::Yellow, FColor::Orange, FColor::Red };
    GEngine->AddOnScreenDebugMessage(DebugMessageKey, 1.0e6f, StageColors[static_cast<uint8>(Stage)],
        FString::Printf(TEXT("Emotional pressure: %.1f  (%s)%s"), Pressure, StageName(Stage),
            bCollapsing ? TEXT("  COLLAPSING") : TEXT("")));
#endif
}

#if !UE_BUILD_SHIPPING
namespace
{
    UWWNSEmotionalPressureSubsystem* GetPressureForCommand(UWorld* World)
    {
        const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
        UWWNSEmotionalPressureSubsystem* Subsystem = GameInstance ? GameInstance->GetSubsystem<UWWNSEmotionalPressureSubsystem>() : nullptr;
        if (!Subsystem)
        {
            UE_LOG(LogWWNSPressure, Warning, TEXT("No emotional pressure here: start a game or PIE session first."));
        }
        return Subsystem;
    }

    float ParseAmount(const TArray<FString>& Args)
    {
        return Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
    }

    FAutoConsoleCommandWithWorldAndArgs GPressureAddCommand(
        TEXT("wwns.Pressure.Add"),
        TEXT("Add emotional pressure (negative calms). Usage: wwns.Pressure.Add 20"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (UWWNSEmotionalPressureSubsystem* Subsystem = GetPressureForCommand(World))
            {
                Subsystem->AddPressure(ParseAmount(Args), TEXT("Console"));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs GPressureSetCommand(
        TEXT("wwns.Pressure.Set"),
        TEXT("Set emotional pressure, 0-100. Usage: wwns.Pressure.Set 75"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (UWWNSEmotionalPressureSubsystem* Subsystem = GetPressureForCommand(World))
            {
                Subsystem->SetPressure(ParseAmount(Args), TEXT("Console"));
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs GPressureResetCommand(
        TEXT("wwns.Pressure.Reset"),
        TEXT("Set emotional pressure to 0 and cancel a collapse."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
        {
            if (UWWNSEmotionalPressureSubsystem* Subsystem = GetPressureForCommand(World))
            {
                Subsystem->ResetPressure();
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs GPressureDebugCommand(
        TEXT("wwns.Pressure.Debug"),
        TEXT("Show emotional pressure and its stage on screen. Usage: wwns.Pressure.Debug 1|0"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            GPressureDebugDisplay = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
            if (const UWWNSEmotionalPressureSubsystem* Subsystem = GetPressureForCommand(World))
            {
                UE_LOG(LogWWNSPressure, Display, TEXT("Pressure %.1f, stage %s."),
                    Subsystem->GetCurrentPressure(), StageName(Subsystem->GetStage()));
                Subsystem->UpdateDebugDisplay();
            }
            else if (!GPressureDebugDisplay && GEngine)
            {
                GEngine->RemoveOnScreenDebugMessage(DebugMessageKey);
            }
        }));
}
#endif
