#include "MemoryEchoScene.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "Styling/CoreStyle.h"
#include "WWNSLogLibrary.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

/** Speaker name and line, centred near the bottom of the screen. */
class SMemorySubtitle : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMemorySubtitle) {}
        SLATE_ARGUMENT(FLinearColor, SpeakerColor)
        SLATE_ARGUMENT(FLinearColor, TextColor)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        SetVisibility(EVisibility::HitTestInvisible);   // never steals input

        ChildSlot
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Bottom)
        .Padding(FMargin(60.0f, 0.0f, 60.0f, 72.0f))
        [
            SNew(SBox)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                [
                    SAssignNew(SpeakerText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
                    .ColorAndOpacity(InArgs._SpeakerColor)
                    .ShadowOffset(FVector2D(1.0f, 1.0f))
                    .ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f))
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                .Padding(0.0f, 4.0f, 0.0f, 0.0f)
                [
                    SAssignNew(LineText, STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 24))
                    .ColorAndOpacity(InArgs._TextColor)
                    .Justification(ETextJustify::Center)
                    // A fixed wrap width: auto-wrap inside a centred box wraps
                    // after every couple of words.
                    .WrapTextAt(900.0f)
                    .ShadowOffset(FVector2D(1.5f, 1.5f))
                    .ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
                ]
            ]
        ];

        SetRenderOpacity(0.0f);
    }

    void SetLine(const FText& Speaker, const FText& Line)
    {
        SpeakerText->SetText(Speaker);
        SpeakerText->SetVisibility(Speaker.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
        LineText->SetText(Line);
    }

private:
    TSharedPtr<STextBlock> SpeakerText;
    TSharedPtr<STextBlock> LineText;
};

AMemoryEchoScene::AMemoryEchoScene()
{
    // Ticks only while a scene or its return lines are running.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool AMemoryEchoScene::PlayScene()
{
    if (bScenePlaying)
    {
        return false;
    }

    if (!Sequence)
    {
        UWWNSLogLibrary::LogEvent(
            EWWNSLogChannel::Memory, EWWNSLogLevel::Warning,
            TEXT("No Sequence assigned; the memory scene cannot play."), this);
        return false;
    }

    if (!SequencePlayer)
    {
        FMovieSceneSequencePlaybackSettings Settings;
        Settings.bDisableMovementInput = true;
        Settings.bDisableLookAtInput = true;
        Settings.bHidePlayer = true;
        Settings.bHideHud = true;
        // Hold the last frame: the trigger closes the view over the end of the
        // scene and only then hands the camera back.
        Settings.bPauseAtEnd = true;

        ALevelSequenceActor* OutActor = nullptr;
        SequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, OutActor);
        SequenceActor = OutActor;
        if (!SequencePlayer)
        {
            UWWNSLogLibrary::LogEvent(
                EWWNSLogChannel::Memory, EWWNSLogLevel::Error,
                TEXT("Could not create a player for the memory sequence."), this);
            return false;
        }
        SequencePlayer->OnFinished.AddDynamic(this, &AMemoryEchoScene::HandleSequenceFinished);
    }

    SequencePlayer->SetPlaybackPosition(
        FMovieSceneSequencePlaybackParams(SequencePlayer->GetStartTime().Time, EUpdatePositionMethod::Jump));
    SequencePlayer->Play();

    bScenePlaying = true;
    bEndingSent = false;
    bShowingReturnLines = false;
    EnsureSubtitleWidget();
    SetActorTickEnabled(true);

    UWWNSLogLibrary::LogEvent(
        EWWNSLogChannel::Memory, EWWNSLogLevel::Info,
        FString::Printf(TEXT("Memory scene started: %s"), *Sequence->GetName()), this);
    return true;
}

void AMemoryEchoScene::StopScene()
{
    if (!bScenePlaying)
    {
        return;
    }

    bScenePlaying = false;
    if (SequencePlayer)
    {
        // Stopping restores what the sequence changed: the view target goes
        // back to the player and the pawn is shown and given input again.
        SequencePlayer->Stop();
    }

    bShowingReturnLines = ReturnLines.Num() > 0;
    ReturnElapsed = 0.0f;
    if (bShowingReturnLines)
    {
        UpdateSubtitles(ReturnLines, 0.0f);
    }
    else
    {
        RemoveSubtitleWidget();
        SetActorTickEnabled(false);
    }

    UWWNSLogLibrary::LogEvent(
        EWWNSLogChannel::Memory, EWWNSLogLevel::Info, TEXT("Memory scene stopped."), this);
}

void AMemoryEchoScene::HandleSequenceFinished()
{
    if (bScenePlaying && !bEndingSent)
    {
        bEndingSent = true;
        OnSceneEnding.Broadcast();
    }
    OnSceneFinished.Broadcast();
}

void AMemoryEchoScene::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bScenePlaying && SequencePlayer)
    {
        const double Start = SequencePlayer->GetStartTime().AsSeconds();
        const float Time = static_cast<float>(SequencePlayer->GetCurrentTime().AsSeconds() - Start);
        const float Length = static_cast<float>(SequencePlayer->GetEndTime().AsSeconds() - Start);
        UpdateSubtitles(Lines, Time);

        if (!bEndingSent && Time >= Length - EndLeadSeconds)
        {
            bEndingSent = true;
            OnSceneEnding.Broadcast();
        }
        return;
    }

    if (bShowingReturnLines)
    {
        ReturnElapsed += DeltaSeconds;
        UpdateSubtitles(ReturnLines, ReturnElapsed);

        float LastEnd = 0.0f;
        for (const FMemorySceneLine& Line : ReturnLines)
        {
            LastEnd = FMath::Max(LastEnd, Line.StartTime + Line.Duration);
        }
        if (ReturnElapsed > LastEnd)
        {
            bShowingReturnLines = false;
            RemoveSubtitleWidget();
            SetActorTickEnabled(false);
        }
    }
}

void AMemoryEchoScene::UpdateSubtitles(const TArray<FMemorySceneLine>& Source, float Time)
{
    EnsureSubtitleWidget();
    if (!SubtitleWidget.IsValid())
    {
        return;
    }

    const FMemorySceneLine* Active = nullptr;
    for (const FMemorySceneLine& Line : Source)
    {
        if (Time >= Line.StartTime && Time < Line.StartTime + Line.Duration)
        {
            Active = &Line;   // later lines win if two overlap
        }
    }

    if (!Active)
    {
        SubtitleWidget->SetRenderOpacity(0.0f);
        return;
    }

    const float Fade = FMath::Max(SubtitleFadeSeconds, KINDA_SMALL_NUMBER);
    const float In = FMath::Clamp((Time - Active->StartTime) / Fade, 0.0f, 1.0f);
    const float Out = FMath::Clamp((Active->StartTime + Active->Duration - Time) / Fade, 0.0f, 1.0f);

    SubtitleWidget->SetLine(Active->Speaker, Active->Text);
    SubtitleWidget->SetRenderOpacity(FMath::Min(In, Out));
}

void AMemoryEchoScene::EnsureSubtitleWidget()
{
    if (SubtitleWidget.IsValid())
    {
        return;
    }

    UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!Viewport)
    {
        return;
    }

    SubtitleWidget = SNew(SMemorySubtitle)
        .SpeakerColor(SpeakerColor)
        .TextColor(TextColor);
    // Above the echo darkness (-100), so lines stay readable while it moves.
    Viewport->AddViewportWidgetContent(SubtitleWidget.ToSharedRef(), 50);
}

void AMemoryEchoScene::RemoveSubtitleWidget()
{
    if (!SubtitleWidget.IsValid())
    {
        return;
    }

    if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
    {
        Viewport->RemoveViewportWidgetContent(SubtitleWidget.ToSharedRef());
    }
    SubtitleWidget.Reset();
}

void AMemoryEchoScene::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (SequencePlayer && bScenePlaying)
    {
        SequencePlayer->Stop();
    }
    bScenePlaying = false;
    RemoveSubtitleWidget();

    Super::EndPlay(EndPlayReason);
}
