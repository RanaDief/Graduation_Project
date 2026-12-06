#include "WWNSSymbolSequencePuzzle.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryEchoDataAsset.h"
#include "MemoryEchoSubsystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "WWNSLog.h"
#include "WWNSPuzzleSymbol.h"
#include "WWNSSubtitleSubsystem.h"
#include "WWNSSymbolPuzzleConfig.h"

AWWNSSymbolSequencePuzzle::AWWNSSymbolSequencePuzzle()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    Puzzle = CreateDefaultSubobject<UWWNSPuzzleComponent>(TEXT("Puzzle"));
    Puzzle->bStepsMustBeInOrder = true;
    Puzzle->bSolveWhenAllStepsComplete = true;
    Puzzle->bResetStepsOnFailure = true;
    Puzzle->bCompleteStepsFromInspectedClues = false;
}

void AWWNSSymbolSequencePuzzle::BeginPlay()
{
    ApplyConfig();
    Super::BeginPlay();

    if (Door)
    {
        if (USceneComponent* DoorRoot = Door->GetRootComponent())
        {
            DoorRoot->SetMobility(EComponentMobility::Movable);
        }
        ClosedDoorTransform = Door->GetActorTransform();
    }

    Puzzle->OnStepCompleted.AddDynamic(this, &AWWNSSymbolSequencePuzzle::HandleStepCompleted);
    Puzzle->OnPuzzleFailed.AddDynamic(this, &AWWNSSymbolSequencePuzzle::HandlePuzzleFailed);
    Puzzle->OnStepsReset.AddDynamic(this, &AWWNSSymbolSequencePuzzle::HandleStepsReset);
    Puzzle->OnPuzzleSolved.AddDynamic(this, &AWWNSSymbolSequencePuzzle::HandlePuzzleSolved);
    Puzzle->OnStateChanged.AddDynamic(this, &AWWNSSymbolSequencePuzzle::HandleStateChanged);

    for (AWWNSPuzzleSymbol* Symbol : Symbols)
    {
        if (Symbol)
        {
            Symbol->OnPressed.AddUObject(this, &AWWNSSymbolSequencePuzzle::HandleSymbolPressed);
        }
    }
    CheckSetup();

    bRevealed = ShouldStartRevealed();
    if (!bRevealed)
    {
        const UGameInstance* GameInstance = GetGameInstance();
        if (UMemoryEchoSubsystem* Memories = GameInstance ? GameInstance->GetSubsystem<UMemoryEchoSubsystem>() : nullptr)
        {
            Memories->OnMemoryActivated.AddDynamic(this, &AWWNSSymbolSequencePuzzle::HandleMemoryActivated);
        }
    }

    if (Puzzle->IsSolved())
    {
        bDoorOpen = true;
        SetDoorAlpha(1.0f);
    }
    SyncSymbols();
}

void AWWNSSymbolSequencePuzzle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    const UGameInstance* GameInstance = GetGameInstance();
    if (UMemoryEchoSubsystem* Memories = GameInstance ? GameInstance->GetSubsystem<UMemoryEchoSubsystem>() : nullptr)
    {
        Memories->OnMemoryActivated.RemoveAll(this);
    }
    for (AWWNSPuzzleSymbol* Symbol : Symbols)
    {
        if (Symbol)
        {
            Symbol->OnPressed.RemoveAll(this);
        }
    }
    StopVoice();
    Super::EndPlay(EndPlayReason);
}

void AWWNSSymbolSequencePuzzle::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!bDoorOpening)
    {
        SetActorTickEnabled(false);
        return;
    }

    DoorAlpha = DoorOpenSeconds > 0.0f ? FMath::Min(DoorAlpha + DeltaSeconds / DoorOpenSeconds, 1.0f) : 1.0f;
    SetDoorAlpha(DoorAlpha);
    if (DoorAlpha >= 1.0f)
    {
        FinishDoor();
    }
}

void AWWNSSymbolSequencePuzzle::RevealSymbols()
{
    if (bRevealed)
    {
        return;
    }
    bRevealed = true;
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Symbol puzzle '%s': symbols revealed."), *Puzzle->PuzzleID.ToString());
    SyncSymbols();
    OnSymbolsRevealed.Broadcast(this);
}

void AWWNSSymbolSequencePuzzle::OpenDoor()
{
    if (bDoorOpen || bDoorOpening)
    {
        return;
    }
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Symbol puzzle '%s': door opening."), *Puzzle->PuzzleID.ToString());
    if (!Door || DoorOpenSeconds <= 0.0f)
    {
        SetDoorAlpha(1.0f);
        FinishDoor();
        return;
    }
    bDoorOpening = true;
    DoorAlpha = 0.0f;
    SetActorTickEnabled(true);
}

void AWWNSSymbolSequencePuzzle::ApplyConfig()
{
    Puzzle->bStepsMustBeInOrder = true;
    Puzzle->bSolveWhenAllStepsComplete = true;
    Puzzle->bResetStepsOnFailure = true;
    Puzzle->bCompleteStepsFromInspectedClues = false;

    if (!Config)
    {
        return;
    }
    Puzzle->PuzzleID = Config->PuzzleID;
    Puzzle->RequiredSteps = Config->Sequence;
    Puzzle->PressurePerFailure = Config->PressurePerFailure;
    Puzzle->MaxFailurePressure = Config->MaxFailurePressure;
}

void AWWNSSymbolSequencePuzzle::CheckSetup() const
{
    const FString Name = GetName();
    if (!Config)
    {
        UE_LOG(LogWWNSPuzzle, Warning, TEXT("Symbol puzzle %s has no Config."), *Name);
    }
    if (Puzzle->PuzzleID.IsNone())
    {
        UE_LOG(LogWWNSPuzzle, Warning, TEXT("Symbol puzzle %s has no PuzzleID: it cannot be saved."), *Name);
    }
    if (Puzzle->RequiredSteps.Num() == 0)
    {
        UE_LOG(LogWWNSPuzzle, Warning, TEXT("Symbol puzzle %s has an empty Sequence: it cannot be solved."), *Name);
    }
    for (const FName& Step : Puzzle->RequiredSteps)
    {
        if (!FindSymbol(Step))
        {
            UE_LOG(LogWWNSPuzzle, Warning, TEXT("Symbol puzzle %s: no symbol has StepID '%s'."), *Name, *Step.ToString());
        }
    }
    if (!Door)
    {
        UE_LOG(LogWWNSPuzzle, Log, TEXT("Symbol puzzle %s has no Door; OnDoorOpened still fires."), *Name);
    }
}

bool AWWNSSymbolSequencePuzzle::ShouldStartRevealed() const
{
    if (!Config || !Config->RevealMemory || Puzzle->GetState() != EWWNSPuzzleState::Unsolved)
    {
        return true;
    }
    const UGameInstance* GameInstance = GetGameInstance();
    const UMemoryEchoSubsystem* Memories = GameInstance ? GameInstance->GetSubsystem<UMemoryEchoSubsystem>() : nullptr;
    return !Memories || Memories->HasMemoryPlayed(Config->RevealMemory->MemoryID);
}

void AWWNSSymbolSequencePuzzle::SyncSymbols()
{
    for (AWWNSPuzzleSymbol* Symbol : Symbols)
    {
        if (!Symbol)
        {
            continue;
        }
        Symbol->SetInputLocked(bRejecting);
        if (!bRevealed)
        {
            Symbol->SetState(EWWNSSymbolState::Hidden);
        }
        else if (Puzzle->IsSolved())
        {
            Symbol->SetState(EWWNSSymbolState::Connected);
        }
        else if (Puzzle->IsStepComplete(Symbol->StepID))
        {
            Symbol->SetState(EWWNSSymbolState::Active);
        }
        else
        {
            Symbol->SetState(EWWNSSymbolState::Idle);
        }
    }
}

void AWWNSSymbolSequencePuzzle::HandleSymbolPressed(AWWNSPuzzleSymbol* Symbol)
{
    if (!Symbol || !bRevealed || bRejecting || Puzzle->IsSolved() || Symbol->GetState() != EWWNSSymbolState::Idle)
    {
        return;
    }

    PressedSymbol = Symbol;
    if (Puzzle->RequiredSteps.Contains(Symbol->StepID))
    {
        Puzzle->CompleteStep(Symbol->StepID);
    }
    else
    {
        Puzzle->Fail();
    }
    PressedSymbol = nullptr;
}

void AWWNSSymbolSequencePuzzle::HandleStepCompleted(UWWNSPuzzleComponent* InPuzzle, FName StepID)
{
    if (AWWNSPuzzleSymbol* Symbol = FindSymbol(StepID))
    {
        Symbol->SetState(EWWNSSymbolState::Active);
        PlaySound(Config ? Config->CorrectSound : nullptr, Symbol);
    }
}

void AWWNSSymbolSequencePuzzle::HandlePuzzleFailed(UWWNSPuzzleComponent* InPuzzle, int32 FailedAttempts, float PressureDelta)
{
    AWWNSPuzzleSymbol* Wrong = PressedSymbol.Get();
    bRejecting = true;
    for (AWWNSPuzzleSymbol* Symbol : Symbols)
    {
        if (Symbol)
        {
            Symbol->SetInputLocked(true);
        }
    }
    if (Wrong)
    {
        Wrong->SetState(EWWNSSymbolState::Rejected);
    }
    PlaySound(Config ? Config->WrongSound : nullptr, Wrong ? static_cast<const AActor*>(Wrong) : this);

    const float Seconds = Config ? Config->RejectSeconds : 0.0f;
    if (Seconds > 0.0f)
    {
        GetWorldTimerManager().SetTimer(RejectTimer, this, &AWWNSSymbolSequencePuzzle::FinishRejection, Seconds, false);
    }
    else
    {
        GetWorldTimerManager().ClearTimer(RejectTimer);
    }
}

void AWWNSSymbolSequencePuzzle::HandleStepsReset(UWWNSPuzzleComponent* InPuzzle)
{
    if (!bRejecting || !GetWorldTimerManager().IsTimerActive(RejectTimer))
    {
        FinishRejection();
    }
}

void AWWNSSymbolSequencePuzzle::FinishRejection()
{
    bRejecting = false;
    GetWorldTimerManager().ClearTimer(RejectTimer);
    SyncSymbols();
}

void AWWNSSymbolSequencePuzzle::HandlePuzzleSolved(UWWNSPuzzleComponent* InPuzzle)
{
    bRejecting = false;
    GetWorldTimerManager().ClearTimer(RejectTimer);
    SyncSymbols();
    PlaySound(Config ? Config->SolvedSound : nullptr, this);
    NextLine = 0;
    ShowNextSolvedLine();
}

void AWWNSSymbolSequencePuzzle::ShowNextSolvedLine()
{
    const UGameInstance* GameInstance = GetGameInstance();
    UWWNSSubtitleSubsystem* Subtitles = GameInstance ? GameInstance->GetSubsystem<UWWNSSubtitleSubsystem>() : nullptr;

    while (Config && Config->SolvedLines.IsValidIndex(NextLine))
    {
        const FWWNSSymbolPuzzleLine& Line = Config->SolvedLines[NextLine++];
        float Seconds = Line.Seconds;
        StopVoice();
        if (Line.Voice)
        {
            const float VoiceSeconds = Line.Voice->GetDuration();
            if (VoiceSeconds >= INDEFINITELY_LOOPING_DURATION)
            {
                UE_LOG(LogWWNSPuzzle, Warning, TEXT("Symbol puzzle %s: solved line %d's voice %s loops; using the line's Seconds instead."),
                    *GetName(), NextLine - 1, *Line.Voice->GetName());
            }
            else
            {
                Seconds = FMath::Max(Seconds, VoiceSeconds);
            }
            const AActor* From = Door ? Door.Get() : static_cast<const AActor*>(this);
            VoiceAudio = UGameplayStatics::SpawnSoundAtLocation(this, Line.Voice, From->GetActorLocation());
        }
        if (Seconds <= 0.0f && !Line.Text.IsEmpty())
        {
            Seconds = UWWNSSubtitleSubsystem::GetReadingSeconds(Line.Text);
        }
        if (Subtitles && !Line.Text.IsEmpty())
        {
            Subtitles->ShowSubtitle(Line.Text, Seconds, Line.Speaker);
        }
        if (Seconds > 0.0f)
        {
            GetWorldTimerManager().SetTimer(LineTimer, this, &AWWNSSymbolSequencePuzzle::ShowNextSolvedLine, Seconds, false);
            return;
        }
    }
    OpenDoor();
}

void AWWNSSymbolSequencePuzzle::HandleStateChanged(UWWNSPuzzleComponent* InPuzzle, EWWNSPuzzleState NewState, EWWNSPuzzleState OldState)
{
    if (NewState != EWWNSPuzzleState::Solved && (bDoorOpen || bDoorOpening || GetWorldTimerManager().IsTimerActive(LineTimer)))
    {
        GetWorldTimerManager().ClearTimer(LineTimer);
        StopVoice();
        bDoorOpen = false;
        bDoorOpening = false;
        DoorAlpha = 0.0f;
        SetDoorAlpha(0.0f);
        SetActorTickEnabled(false);
    }
    if (!bRejecting)
    {
        SyncSymbols();
    }
}

void AWWNSSymbolSequencePuzzle::HandleMemoryActivated(UMemoryEchoDataAsset* Memory)
{
    if (Config && Config->RevealMemory && Memory && Memory->MemoryID == Config->RevealMemory->MemoryID)
    {
        RevealSymbols();
    }
}

void AWWNSSymbolSequencePuzzle::SetDoorAlpha(float Alpha)
{
    if (!Door)
    {
        return;
    }
    const float Eased = FMath::SmoothStep(0.0f, 1.0f, Alpha);
    const FQuat ClosedRotation = ClosedDoorTransform.GetRotation();
    const FVector Location = ClosedDoorTransform.GetLocation() + ClosedRotation.RotateVector(DoorOpenOffset) * Eased;
    const FQuat Rotation = ClosedRotation * FQuat::Slerp(FQuat::Identity, DoorOpenRotation.Quaternion(), Eased);
    Door->SetActorLocationAndRotation(Location, Rotation);
}

void AWWNSSymbolSequencePuzzle::FinishDoor()
{
    bDoorOpening = false;
    bDoorOpen = true;
    DoorAlpha = 1.0f;
    SetActorTickEnabled(false);
    UE_LOG(LogWWNSPuzzle, Log, TEXT("Symbol puzzle '%s': door open."), *Puzzle->PuzzleID.ToString());
    OnDoorOpened.Broadcast(this);
}

void AWWNSSymbolSequencePuzzle::PlaySound(USoundBase* Sound, const AActor* At) const
{
    if (Sound && At)
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, At->GetActorLocation());
    }
}

void AWWNSSymbolSequencePuzzle::StopVoice()
{
    if (UAudioComponent* Audio = VoiceAudio.Get())
    {
        Audio->Stop();
    }
    VoiceAudio.Reset();
}

AWWNSPuzzleSymbol* AWWNSSymbolSequencePuzzle::FindSymbol(FName StepID) const
{
    for (AWWNSPuzzleSymbol* Symbol : Symbols)
    {
        if (Symbol && Symbol->StepID == StepID)
        {
            return Symbol;
        }
    }
    return nullptr;
}
