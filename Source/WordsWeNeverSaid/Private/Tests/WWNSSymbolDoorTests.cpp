#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/StaticMeshActor.h"
#include "MemoryEchoDataAsset.h"
#include "MemoryEchoSubsystem.h"
#include "MemoryTrackingSubsystem.h"
#include "Misc/ScopeExit.h"
#include "Sound/SoundWave.h"
#include "StoryProgressionSubsystem.h"
#include "WWNSProgressionController.h"
#include "WWNSGameUserSettings.h"
#include "WWNSInspectableComponent.h"
#include "WWNSInteractable.h"
#include "WWNSPuzzleComponent.h"
#include "WWNSPuzzleSymbol.h"
#include "WWNSSubtitleSubsystem.h"
#include "WWNSSymbolDoorTestListener.h"
#include "WWNSSymbolPuzzleConfig.h"
#include "WWNSSymbolSequencePuzzle.h"
#include "WWNSTestGame.h"
#include "WWNS_SaveGame.h"

namespace WWNSSymbolDoorTests
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

    using ESymbol = EWWNSSymbolState;
    using namespace WWNSTests;

    const FName MemoryStep(TEXT("Symbol_Memory"));
    const FName AccidentStep(TEXT("Symbol_Accident"));
    const FName ComaStep(TEXT("Symbol_Coma"));
    const FVector DoorStart(100.0, 200.0, 50.0);

    struct FDoorTestGame : FPressureTestGame
    {
        FDoorTestGame()
        {
            if (World)
            {
                World->InitializeActorsForPlay(FURL());
            }
        }
    };

    UWWNSSymbolPuzzleConfig* MakeConfig()
    {
        UWWNSSymbolPuzzleConfig* Config = NewObject<UWWNSSymbolPuzzleConfig>(GetTransientPackage());
        Config->PuzzleID = TEXT("Test.SymbolDoor");
        Config->Sequence = { MemoryStep, AccidentStep, ComaStep };
        Config->PressurePerFailure = 5.0f;
        Config->MaxFailurePressure = 15.0f;
        Config->RejectSeconds = 0.8f;
        return Config;
    }

    UMemoryEchoDataAsset* MakeMemory(FName MemoryID)
    {
        UMemoryEchoDataAsset* Memory = NewObject<UMemoryEchoDataAsset>(GetTransientPackage());
        Memory->MemoryID = MemoryID;
        return Memory;
    }

    AWWNSPuzzleSymbol* SpawnSymbol(UWorld* World, FName StepID)
    {
        AWWNSPuzzleSymbol* Symbol = World->SpawnActor<AWWNSPuzzleSymbol>();
        Symbol->StepID = StepID;
        return Symbol;
    }

    struct FRig
    {
        AWWNSSymbolSequencePuzzle* Actor = nullptr;
        UWWNSPuzzleComponent* Puzzle = nullptr;
        AWWNSPuzzleSymbol* Memory = nullptr;
        AWWNSPuzzleSymbol* Accident = nullptr;
        AWWNSPuzzleSymbol* Coma = nullptr;
        AStaticMeshActor* Door = nullptr;
        UWWNSSymbolDoorTestListener* Listener = nullptr;

        FRig(UWorld* World, UWWNSSymbolPuzzleConfig* Config, bool bBeginPlay = true, bool bSymbolsFirst = true)
        {
            Memory = SpawnSymbol(World, MemoryStep);
            Accident = SpawnSymbol(World, AccidentStep);
            Coma = SpawnSymbol(World, ComaStep);
            Door = World->SpawnActor<AStaticMeshActor>(DoorStart, FRotator::ZeroRotator);
            Actor = World->SpawnActor<AWWNSSymbolSequencePuzzle>();
            Actor->Config = Config;
            Actor->Symbols = { Coma, Memory, Accident };
            Actor->Door = Door;
            Actor->DoorOpenOffset = FVector(0.0, 120.0, 0.0);
            Actor->DoorOpenRotation = FRotator::ZeroRotator;
            Actor->DoorOpenSeconds = 0.0f;
            Puzzle = Actor->GetPuzzle();
            Listener = NewObject<UWWNSSymbolDoorTestListener>(Actor);
            Listener->Listen(Actor);
            if (bBeginPlay)
            {
                BeginPlay(bSymbolsFirst);
            }
        }

        void BeginPlay(bool bSymbolsFirst = true)
        {
            if (!bSymbolsFirst)
            {
                Actor->DispatchBeginPlay();
            }
            for (AWWNSPuzzleSymbol* Symbol : Actor->Symbols)
            {
                if (Symbol)
                {
                    Symbol->DispatchBeginPlay();
                }
            }
            if (bSymbolsFirst)
            {
                Actor->DispatchBeginPlay();
            }
        }

        void Destroy()
        {
            Actor->Destroy();
            for (AWWNSPuzzleSymbol* Symbol : { Memory, Accident, Coma })
            {
                Symbol->Destroy();
            }
            Door->Destroy();
        }

        TArray<AWWNSPuzzleSymbol*> InOrder() const { return { Memory, Accident, Coma }; }

        bool AllIn(ESymbol State) const
        {
            return Memory->GetState() == State && Accident->GetState() == State && Coma->GetState() == State;
        }

        int32 CountIn(ESymbol State) const
        {
            return int32(Memory->GetState() == State) + int32(Accident->GetState() == State) + int32(Coma->GetState() == State);
        }

        bool AnyUsable() const
        {
            return IWWNSInteractable::Execute_CanInteract(Memory, nullptr)
                || IWWNSInteractable::Execute_CanInteract(Accident, nullptr)
                || IWWNSInteractable::Execute_CanInteract(Coma, nullptr);
        }

        double DoorTravel() const { return FVector::Dist(Door->GetActorLocation(), DoorStart); }
    };

    bool Press(AWWNSPuzzleSymbol* Symbol)
    {
        if (!IWWNSInteractable::Execute_CanInteract(Symbol, nullptr))
        {
            return false;
        }
        IWWNSInteractable::Execute_Interact(Symbol, nullptr);
        return true;
    }

    void ForcePress(AWWNSPuzzleSymbol* Symbol)
    {
        IWWNSInteractable::Execute_Interact(Symbol, nullptr);
    }

    struct FScopedReduceFlashing
    {
        UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
        bool bOld = Settings ? Settings->bReduceFlashing : false;

        explicit FScopedReduceFlashing(bool bReduce)
        {
            if (Settings)
            {
                Settings->bReduceFlashing = bReduce;
            }
        }

        ~FScopedReduceFlashing()
        {
            if (Settings)
            {
                Settings->bReduceFlashing = bOld;
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorOrdersTest, "WordsWeNeverSaid.SymbolDoor.EveryPressOrder", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorOrdersTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    const int32 Orders[6][3] = { {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0} };
    const int32 ExpectedFailures[6] = { 0, 2, 2, 2, 1, 2 };
    const int32 ExpectedLit[6] = { 0, 0, 0, 1, 2, 1 };
    const TCHAR* Names[3] = { TEXT("Memory"), TEXT("Accident"), TEXT("Coma") };

    for (int32 Index = 0; Index < 6; ++Index)
    {
        FScopedPressureSettings Settings(false);
        FDoorTestGame Game;
        UTEST_NOT_NULL("World", Game.World);
        FRig Rig(Game.World, MakeConfig());
        const TArray<AWWNSPuzzleSymbol*> Symbols = Rig.InOrder();
        const int32* Order = Orders[Index];
        const FString What = FString::Printf(TEXT("%s > %s > %s"), Names[Order[0]], Names[Order[1]], Names[Order[2]]);
        const bool bCorrect = Index == 0;

        for (int32 Step = 0; Step < 3; ++Step)
        {
            TestTrue(What + TEXT(": symbol can be pressed"), Press(Symbols[Order[Step]]));
            AdvanceTimers(Game.World, 1.0f);
        }

        TestEqual(What + TEXT(": solved only in the right order"), Rig.Puzzle->IsSolved(), bCorrect);
        TestEqual(What + TEXT(": door open only in the right order"), Rig.Actor->IsDoorOpen(), bCorrect);
        TestEqual(What + TEXT(": failed attempts"), Rig.Puzzle->GetFailedAttempts(), ExpectedFailures[Index]);
        TestEqual(What + TEXT(": pressure"), Game.Pressure->GetCurrentPressure(), 5.0f * ExpectedFailures[Index]);
        if (bCorrect)
        {
            TestTrue(What + TEXT(": symbols connected"), Rig.AllIn(ESymbol::Connected));
            TestEqual(What + TEXT(": door moved"), Rig.DoorTravel(), 120.0, 0.01);
        }
        else
        {
            TestEqual(What + TEXT(": lit symbols left"), Rig.CountIn(ESymbol::Active), ExpectedLit[Index]);
            TestEqual(What + TEXT(": door stayed shut"), Rig.DoorTravel(), 0.0, 0.01);
            for (AWWNSPuzzleSymbol* Symbol : Symbols)
            {
                Press(Symbol);
            }
            TestTrue(What + TEXT(": still solvable afterwards"), Rig.Puzzle->IsSolved());
            TestTrue(What + TEXT(": door opens afterwards"), Rig.Actor->IsDoorOpen());
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorWrongTest, "WordsWeNeverSaid.SymbolDoor.WrongSymbol", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorWrongTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    FScopedPressureSettings Settings(false);
    FScopedReduceFlashing Flashing(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    FRig Rig(Game.World, MakeConfig());

    TestTrue("Starts idle", Rig.AllIn(ESymbol::Idle));
    TestEqual("Starts unsolved", Rig.Puzzle->GetState(), EWWNSPuzzleState::Unsolved);

    TestTrue("Wrong first symbol can be pressed", Press(Rig.Accident));
    TestEqual("Wrong first symbol is rejected", Rig.Accident->GetState(), ESymbol::Rejected);
    TestTrue("Rejected symbol flickers", Rig.Accident->IsFlickering());
    TestTrue("Puzzle is rejecting", Rig.Actor->IsRejecting());
    TestEqual("One failed attempt", Rig.Puzzle->GetFailedAttempts(), 1);
    TestEqual("Pressure rises slightly", Game.Pressure->GetCurrentPressure(), 5.0f);
    TestEqual("Pressure source is the puzzle", Game.Listener->LastSource, Rig.Puzzle->PuzzleID);
    TestFalse("No symbol usable while rejecting", Rig.AnyUsable());

    TestFalse("Press during the flicker is refused", Press(Rig.Memory));
    ForcePress(Rig.Memory);
    ForcePress(Rig.Accident);
    ForcePress(Rig.Coma);
    TestEqual("Forced presses during the flicker do not count", Rig.Puzzle->GetFailedAttempts(), 1);
    TestEqual("Forced presses during the flicker add no pressure", Game.Pressure->GetCurrentPressure(), 5.0f);
    TestEqual("Forced presses during the flicker light nothing", Rig.CountIn(ESymbol::Active), 0);

    AdvanceTimers(Game.World, 0.4f);
    TestTrue("Still rejecting halfway", Rig.Actor->IsRejecting());
    TestEqual("Still shown as rejected halfway", Rig.Accident->GetState(), ESymbol::Rejected);
    AdvanceTimers(Game.World, 0.5f);
    TestFalse("Rejection over", Rig.Actor->IsRejecting());
    TestTrue("All idle again", Rig.AllIn(ESymbol::Idle));
    TestFalse("Flicker stopped", Rig.Accident->IsFlickering());
    TestTrue("All usable again", Press(Rig.Memory));

    TestEqual("Correct first symbol stays lit", Rig.Memory->GetState(), ESymbol::Active);
    TestEqual("Puzzle in progress", Rig.Puzzle->GetState(), EWWNSPuzzleState::InProgress);
    TestTrue("Wrong second symbol can be pressed", Press(Rig.Coma));
    TestEqual("Wrong second symbol is rejected", Rig.Coma->GetState(), ESymbol::Rejected);
    TestEqual("Lit symbol stays lit during the flicker", Rig.Memory->GetState(), ESymbol::Active);
    TestEqual("Sequence already reset underneath", Rig.Puzzle->GetCompletedSteps().Num(), 0);
    TestEqual("Two failed attempts", Rig.Puzzle->GetFailedAttempts(), 2);
    TestEqual("Pressure rises again", Game.Pressure->GetCurrentPressure(), 10.0f);
    AdvanceTimers(Game.World, 1.0f);
    TestTrue("Sequence reset: all idle", Rig.AllIn(ESymbol::Idle));

    TestTrue("Memory", Press(Rig.Memory));
    TestTrue("Accident", Press(Rig.Accident));
    TestEqual("Two lit", Rig.CountIn(ESymbol::Active), 2);
    TestFalse("Not solved after two", Rig.Puzzle->IsSolved());
    TestTrue("Wrong third is impossible: only Coma is left, so repeat a lit one", !Press(Rig.Memory));
    TestTrue("Coma", Press(Rig.Coma));
    TestTrue("Solved after a recovery", Rig.Puzzle->IsSolved());
    TestTrue("Connected", Rig.AllIn(ESymbol::Connected));
    TestEqual("Solving adds no pressure", Game.Pressure->GetCurrentPressure(), 10.0f);
    TestEqual("Solved event once", Rig.Listener->SolvedCount, 1);

    FDoorTestGame CalmGame;
    FScopedReduceFlashing Reduced(true);
    FRig Calm(CalmGame.World, MakeConfig());
    Press(Calm.Coma);
    TestEqual("Reduce flashing: still rejected", Calm.Coma->GetState(), ESymbol::Rejected);
    if (Reduced.Settings)
    {
        TestFalse("Reduce flashing: no flicker", Calm.Coma->IsFlickering());
    }
    TestTrue("Reduce flashing: still locked for the same time", Calm.Actor->IsRejecting());
    AdvanceTimers(CalmGame.World, 1.0f);
    TestTrue("Reduce flashing: recovers", Calm.AllIn(ESymbol::Idle));

    FDoorTestGame InstantGame;
    UWWNSSymbolPuzzleConfig* Instant = MakeConfig();
    Instant->RejectSeconds = 0.0f;
    FRig Quick(InstantGame.World, Instant);
    Press(Quick.Memory);
    Press(Quick.Coma);
    TestFalse("No reject time: not left rejecting", Quick.Actor->IsRejecting());
    TestTrue("No reject time: reset at once", Quick.AllIn(ESymbol::Idle));
    TestEqual("No reject time: failure still counted", Quick.Puzzle->GetFailedAttempts(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorPressureTest, "WordsWeNeverSaid.SymbolDoor.LitSymbolAndPressureCap", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorPressureTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    FRig Rig(Game.World, MakeConfig());

    Press(Rig.Memory);
    TestFalse("A lit symbol cannot be pressed again", Press(Rig.Memory));
    ForcePress(Rig.Memory);
    TestEqual("Repeating a lit symbol is not a failure", Rig.Puzzle->GetFailedAttempts(), 0);
    TestEqual("Repeating a lit symbol adds no pressure", Game.Pressure->GetCurrentPressure(), 0.0f);
    TestEqual("Repeating a lit symbol keeps it lit", Rig.Memory->GetState(), ESymbol::Active);
    TestEqual("No pressure event at all so far", Game.Listener->ChangedCount, 0);

    for (int32 Attempt = 1; Attempt <= 5; ++Attempt)
    {
        Press(Rig.Coma);
        AdvanceTimers(Game.World, 1.0f);
        TestEqual(FString::Printf(TEXT("Pressure after failure %d"), Attempt),
            Game.Pressure->GetCurrentPressure(), FMath::Min(5.0f * Attempt, 15.0f));
    }
    TestEqual("Failures keep counting past the cap", Rig.Puzzle->GetFailedAttempts(), 5);
    TestEqual("Stage stays Low", Game.Pressure->GetStage(), EWWNSPressureStage::Low);
    TestFalse("Never collapsing", Game.Pressure->IsCollapsing());

    FDoorTestGame DecoyGame;
    FRig WithDecoy(DecoyGame.World, MakeConfig(), false);
    AWWNSPuzzleSymbol* Decoy = SpawnSymbol(DecoyGame.World, TEXT("Symbol_Decoy"));
    WithDecoy.Actor->Symbols.Add(Decoy);
    WithDecoy.BeginPlay();
    Press(WithDecoy.Memory);
    TestTrue("A symbol outside the sequence can be pressed", Press(Decoy));
    TestEqual("A symbol outside the sequence is rejected", Decoy->GetState(), ESymbol::Rejected);
    TestEqual("It counts as a failure", WithDecoy.Puzzle->GetFailedAttempts(), 1);
    TestEqual("It adds pressure", DecoyGame.Pressure->GetCurrentPressure(), 5.0f);
    AdvanceTimers(DecoyGame.World, 1.0f);
    TestEqual("It resets the sequence", WithDecoy.CountIn(ESymbol::Idle), 3);
    TestEqual("It goes back to idle", Decoy->GetState(), ESymbol::Idle);
    Press(WithDecoy.Memory);
    Press(WithDecoy.Accident);
    Press(WithDecoy.Coma);
    TestTrue("Solvable with a decoy present", WithDecoy.Puzzle->IsSolved());
    TestEqual("Decoy joins the solved look", Decoy->GetState(), ESymbol::Connected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorRevealTest, "WordsWeNeverSaid.SymbolDoor.RevealAndClues", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorRevealTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    UMemoryEchoSubsystem* Memories = Game.GameInstance->GetSubsystem<UMemoryEchoSubsystem>();
    UTEST_NOT_NULL("Memory subsystem", Memories);

    UWWNSSymbolPuzzleConfig* Config = MakeConfig();
    Config->RevealMemory = MakeMemory(TEXT("Test.PositiveMemory"));

    AActor* ClueActor = Game.World->SpawnActor<AActor>();
    UWWNSInspectableComponent* Clue = NewObject<UWWNSInspectableComponent>(ClueActor);
    Clue->ClueID = AccidentStep;
    Clue->RegisterComponent();

    FRig Rig(Game.World, Config, false);
    Rig.Puzzle->bCompleteStepsFromInspectedClues = true;
    Rig.Puzzle->bStepsMustBeInOrder = false;
    Rig.BeginPlay(false);

    TestFalse("Not revealed before the memory", Rig.Actor->AreSymbolsRevealed());
    TestTrue("Symbols hidden before the memory", Rig.AllIn(ESymbol::Hidden));
    TestTrue("Hidden symbols are hidden actors", Rig.Memory->IsHidden() && Rig.Accident->IsHidden() && Rig.Coma->IsHidden());
    TestFalse("Hidden symbols have no collision", Rig.Memory->GetActorEnableCollision());
    TestFalse("Hidden symbols cannot be used", Rig.AnyUsable());
    ForcePress(Rig.Memory);
    ForcePress(Rig.Coma);
    TestEqual("Forced press on a hidden symbol does nothing", Rig.Puzzle->GetState(), EWWNSPuzzleState::Unsolved);
    TestEqual("Forced press on a hidden symbol is no failure", Rig.Puzzle->GetFailedAttempts(), 0);

    TestFalse("Config forces clue inspection off", Rig.Puzzle->bCompleteStepsFromInspectedClues);
    TestTrue("Config forces ordered steps on", Rig.Puzzle->bStepsMustBeInOrder);
    Clue->OnInspected.Broadcast(ClueActor, AccidentStep);
    TestEqual("Inspecting a clue is not a door failure", Rig.Puzzle->GetFailedAttempts(), 0);
    TestEqual("Inspecting a clue does not start the door puzzle", Rig.Puzzle->GetState(), EWWNSPuzzleState::Unsolved);
    TestEqual("Inspecting a clue adds no pressure", Game.Pressure->GetCurrentPressure(), 0.0f);

    Memories->ActivateMemory(MakeMemory(TEXT("Test.OtherMemory")));
    TestTrue("Another memory does not reveal them", Rig.AllIn(ESymbol::Hidden));
    TestEqual("No reveal event yet", Rig.Listener->RevealedCount, 0);

    Memories->ActivateMemory(Config->RevealMemory);
    TestTrue("The positive memory reveals them", Rig.Actor->AreSymbolsRevealed());
    TestTrue("Revealed symbols are idle", Rig.AllIn(ESymbol::Idle));
    TestFalse("Revealed symbols are visible", Rig.Memory->IsHidden());
    TestTrue("Revealed symbols have collision", Rig.Memory->GetActorEnableCollision());
    TestEqual("Reveal event once", Rig.Listener->RevealedCount, 1);
    Rig.Actor->RevealSymbols();
    TestEqual("Revealing twice does nothing", Rig.Listener->RevealedCount, 1);

    Clue->OnInspected.Broadcast(ClueActor, AccidentStep);
    TestEqual("Inspecting a clue after the reveal changes nothing", Rig.Puzzle->GetState(), EWWNSPuzzleState::Unsolved);
    TestTrue("Usable after the reveal", Press(Rig.Memory));
    TestEqual("Lit after the reveal", Rig.Memory->GetState(), ESymbol::Active);

    UWWNSSymbolPuzzleConfig* LaterConfig = MakeConfig();
    LaterConfig->PuzzleID = TEXT("Test.Later");
    LaterConfig->RevealMemory = Config->RevealMemory;
    FRig Later(Game.World, LaterConfig);
    TestTrue("A memory already played reveals them from the start", Later.AllIn(ESymbol::Idle));
    TestEqual("No reveal event when they start revealed", Later.Listener->RevealedCount, 0);

    FDoorTestGame OpenGame;
    FRig Open(OpenGame.World, MakeConfig());
    TestTrue("No reveal memory: revealed from the start", Open.AllIn(ESymbol::Idle));

    FDoorTestGame ManualGame;
    UWWNSSymbolPuzzleConfig* ManualConfig = MakeConfig();
    ManualConfig->RevealMemory = MakeMemory(TEXT("Test.NeverPlayed"));
    FRig Manual(ManualGame.World, ManualConfig);
    TestTrue("Hidden until revealed by hand", Manual.AllIn(ESymbol::Hidden));
    Manual.Actor->RevealSymbols();
    TestTrue("RevealSymbols shows them without the memory", Manual.AllIn(ESymbol::Idle));
    TestEqual("RevealSymbols fires the event", Manual.Listener->RevealedCount, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorSolveTest, "WordsWeNeverSaid.SymbolDoor.SolveLinesAndDoor", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorSolveTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    AddExpectedError(TEXT("No game viewport was found"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("Script Msg called by"), EAutomationExpectedErrorFlags::Contains, 0);
    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    UWWNSSubtitleSubsystem* Subtitles = Game.GameInstance->GetSubsystem<UWWNSSubtitleSubsystem>();

    UWWNSSymbolPuzzleConfig* Config = MakeConfig();
    FWWNSSymbolPuzzleLine First;
    First.Speaker = FText::FromString(TEXT("Father"));
    First.Text = FText::FromString(TEXT("Just listen..."));
    First.Seconds = 2.0f;
    FWWNSSymbolPuzzleLine Second;
    Second.Text = FText::FromString(TEXT("I don't want to..."));
    Second.Seconds = 2.0f;
    FWWNSSymbolPuzzleLine Silence;
    Silence.Seconds = 1.0f;
    Config->SolvedLines = { First, Second, Silence };

    FRig Rig(Game.World, Config, false);
    Rig.Actor->DoorOpenSeconds = 1.0f;
    Rig.Actor->DoorOpenOffset = FVector(0.0, 100.0, 0.0);
    Rig.Actor->DoorOpenRotation = FRotator(0.0, 90.0, 0.0);
    Rig.BeginPlay();
    TestTrue("Static door made movable", Rig.Door->GetRootComponent()->Mobility == EComponentMobility::Movable);

    Rig.Actor->GetPuzzle()->Fail();
    TestTrue("A failure reported without a symbol still locks and recovers", Rig.Actor->IsRejecting());
    AdvanceTimers(Game.World, 1.0f);
    TestTrue("Recovered", Rig.AllIn(ESymbol::Idle));

    Press(Rig.Memory);
    Press(Rig.Accident);
    Press(Rig.Coma);
    TestTrue("Solved", Rig.Puzzle->IsSolved());
    TestTrue("Symbols connect", Rig.AllIn(ESymbol::Connected));
    TestFalse("Solved symbols cannot be used", Rig.AnyUsable());
    ForcePress(Rig.Memory);
    TestEqual("Forced press after solving changes nothing", Rig.Listener->SolvedCount, 1);
    TestFalse("Door waits for the voices", Rig.Actor->IsDoorOpen() || Rig.Actor->IsDoorOpening());
    if (Subtitles)
    {
        TestEqual("First line shown", Subtitles->GetCurrentSubtitle().Text.ToString(), FString(TEXT("Just listen...")));
        TestEqual("First line speaker", Subtitles->GetCurrentSubtitle().Speaker.ToString(), FString(TEXT("Father")));
    }

    AdvanceTimers(Game.World, 2.1f);
    if (Subtitles)
    {
        TestEqual("Second line shown", Subtitles->GetCurrentSubtitle().Text.ToString(), FString(TEXT("I don't want to...")));
    }
    TestFalse("Door still shut during the second line", Rig.Actor->IsDoorOpening());
    AdvanceTimers(Game.World, 2.1f);
    TestFalse("Door still shut during the silence", Rig.Actor->IsDoorOpening());
    AdvanceTimers(Game.World, 1.1f);
    TestTrue("Door starts opening after the voices stop", Rig.Actor->IsDoorOpening());
    TestTrue("Door ticks while opening", Rig.Actor->IsActorTickEnabled());
    TestEqual("Door has not moved yet", Rig.DoorTravel(), 0.0, 0.01);

    Rig.Actor->Tick(0.5f);
    TestTrue("Door halfway", Rig.DoorTravel() > 10.0 && Rig.DoorTravel() < 90.0);
    TestFalse("Not open halfway", Rig.Actor->IsDoorOpen());
    TestEqual("No opened event halfway", Rig.Listener->DoorOpenedCount, 0);
    Rig.Actor->Tick(0.6f);
    TestTrue("Door open", Rig.Actor->IsDoorOpen());
    TestFalse("No longer opening", Rig.Actor->IsDoorOpening());
    TestFalse("Tick off again", Rig.Actor->IsActorTickEnabled());
    TestEqual("Door slid by its offset", Rig.DoorTravel(), 100.0, 0.01);
    TestEqual("Door turned by its rotation", Rig.Door->GetActorRotation().Yaw, 90.0, 0.01);
    TestEqual("Opened event once", Rig.Listener->DoorOpenedCount, 1);
    Rig.Actor->OpenDoor();
    Rig.Actor->Tick(1.0f);
    TestEqual("Opening an open door does nothing", Rig.Listener->DoorOpenedCount, 1);

    Rig.Puzzle->ResetPuzzle();
    TestFalse("Reset closes the door", Rig.Actor->IsDoorOpen());
    TestEqual("Reset puts the door back", Rig.DoorTravel(), 0.0, 0.01);
    TestEqual("Reset turns the door back", Rig.Door->GetActorRotation().Yaw, 0.0, 0.01);
    TestTrue("Reset returns the symbols to idle", Rig.AllIn(ESymbol::Idle));
    TestEqual("Reset clears failures", Rig.Puzzle->GetFailedAttempts(), 0);

    Press(Rig.Memory);
    Press(Rig.Accident);
    Press(Rig.Coma);
    AdvanceTimers(Game.World, 2.1f);
    Rig.Puzzle->ResetPuzzle();
    AdvanceTimers(Game.World, 10.0f);
    TestFalse("Reset during the voices cancels the door", Rig.Actor->IsDoorOpening() || Rig.Actor->IsDoorOpen());

    FDoorTestGame EarlyGame;
    FRig Early(EarlyGame.World, MakeConfig());
    Early.Actor->OpenDoor();
    TestTrue("OpenDoor works without solving", Early.Actor->IsDoorOpen());
    TestFalse("Opening by hand does not solve the puzzle", Early.Puzzle->IsSolved());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorVoiceTest, "WordsWeNeverSaid.SymbolDoor.VoicedLines", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorVoiceTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    AddExpectedError(TEXT("No game viewport was found"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("Script Msg called by"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("loops; using the line's Seconds"), EAutomationExpectedErrorFlags::Contains, 1);
    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    UWWNSSubtitleSubsystem* Subtitles = Game.GameInstance->GetSubsystem<UWWNSSubtitleSubsystem>();

    auto MakeVoice = [](float Seconds, bool bLooping = false)
    {
        USoundWave* Voice = NewObject<USoundWave>(GetTransientPackage());
        Voice->Duration = Seconds;
        Voice->bLooping = bLooping;
        return Voice;
    };

    // A 3 s voice on a line set to 1 s: the line lasts 3 s.
    FWWNSSymbolPuzzleLine Long;
    Long.Text = FText::FromString(TEXT("Just listen..."));
    Long.Seconds = 1.0f;
    Long.Voice = MakeVoice(3.0f);
    // A 1 s voice on a line set to 2 s: the line lasts 2 s.
    FWWNSSymbolPuzzleLine Short;
    Short.Text = FText::FromString(TEXT("I don't want to..."));
    Short.Seconds = 2.0f;
    Short.Voice = MakeVoice(1.0f);
    // A voice with no Seconds and no text: the voice's length.
    FWWNSSymbolPuzzleLine VoiceOnly;
    VoiceOnly.Voice = MakeVoice(1.5f);
    // A looping voice cannot be waited for: the line's Seconds are used.
    FWWNSSymbolPuzzleLine Looping;
    Looping.Text = FText::FromString(TEXT("..."));
    Looping.Seconds = 0.5f;
    Looping.Voice = MakeVoice(4.0f, true);

    UWWNSSymbolPuzzleConfig* Config = MakeConfig();
    Config->SolvedLines = { Long, Short, VoiceOnly, Looping };
    FRig Rig(Game.World, Config);

    Press(Rig.Memory);
    Press(Rig.Accident);
    Press(Rig.Coma);
    TestTrue("Solved", Rig.Puzzle->IsSolved());
    if (Subtitles)
    {
        TestEqual("Voiced line's subtitle lasts as long as its voice", Subtitles->GetCurrentSubtitle().Duration, 3.0f, 0.01f);
    }
    AdvanceTimers(Game.World, 2.0f);
    TestFalse("Door waits past the line's Seconds while the voice plays", Rig.Actor->IsDoorOpening());
    if (Subtitles)
    {
        TestEqual("Still on the long voice", Subtitles->GetCurrentSubtitle().Text.ToString(), FString(TEXT("Just listen...")));
    }
    AdvanceTimers(Game.World, 1.1f);
    if (Subtitles)
    {
        TestEqual("Next line after the voice ends", Subtitles->GetCurrentSubtitle().Text.ToString(), FString(TEXT("I don't want to...")));
    }
    AdvanceTimers(Game.World, 1.5f);
    if (Subtitles)
    {
        TestEqual("A short voice keeps the line's longer Seconds", Subtitles->GetCurrentSubtitle().Text.ToString(), FString(TEXT("I don't want to...")));
    }
    AdvanceTimers(Game.World, 0.6f);
    TestFalse("Voice-only line waits for its voice", Rig.Actor->IsDoorOpening());
    AdvanceTimers(Game.World, 1.0f);
    TestFalse("Still waiting for the voice-only line", Rig.Actor->IsDoorOpening());
    AdvanceTimers(Game.World, 0.6f);
    if (Subtitles)
    {
        TestEqual("Looping voice line shown", Subtitles->GetCurrentSubtitle().Text.ToString(), FString(TEXT("...")));
    }
    AdvanceTimers(Game.World, 0.6f);
    TestTrue("Looping voice did not hold the door for its 4 s", Rig.Actor->IsDoorOpen() || Rig.Actor->IsDoorOpening());

    // Reset in the middle of a voiced line cancels the rest.
    Rig.Puzzle->ResetPuzzle();
    Press(Rig.Memory);
    Press(Rig.Accident);
    Press(Rig.Coma);
    AdvanceTimers(Game.World, 1.0f);
    Rig.Puzzle->ResetPuzzle();
    AdvanceTimers(Game.World, 10.0f);
    TestFalse("Reset during a voice cancels the door", Rig.Actor->IsDoorOpening() || Rig.Actor->IsDoorOpen());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorSaveTest, "WordsWeNeverSaid.SymbolDoor.SaveAndRestore", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorSaveTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    AddExpectedError(TEXT("No game viewport was found"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("Script Msg called by"), EAutomationExpectedErrorFlags::Contains, 0);
    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    UMemoryTrackingSubsystem* Tracking = Game.GameInstance->GetSubsystem<UMemoryTrackingSubsystem>();
    UMemoryEchoSubsystem* Memories = Game.GameInstance->GetSubsystem<UMemoryEchoSubsystem>();
    UTEST_NOT_NULL("Tracking subsystem", Tracking);
    UTEST_NOT_NULL("Memory subsystem", Memories);

    UWWNSSymbolPuzzleConfig* Config = MakeConfig();
    Config->RevealMemory = MakeMemory(TEXT("Test.PositiveMemory"));
    FWWNSSymbolPuzzleLine Line;
    Line.Text = FText::FromString(TEXT("Just listen..."));
    Line.Seconds = 2.0f;
    Config->SolvedLines = { Line };

    auto SaveAndReload = [&]()
    {
        UWWNS_SaveGame* Save = NewObject<UWWNS_SaveGame>();
        Tracking->WriteTo(*Save);
        Tracking->ResetProgress();
        Tracking->ReadFrom(*Save);
    };

    FRig Fresh(Game.World, Config);
    TestTrue("New game: hidden", Fresh.AllIn(ESymbol::Hidden));
    Memories->ActivateMemory(Config->RevealMemory);
    Press(Fresh.Accident);
    AdvanceTimers(Game.World, 1.0f);
    Press(Fresh.Memory);
    TestEqual("One lit before saving", Fresh.CountIn(ESymbol::Active), 1);
    Fresh.Destroy();
    SaveAndReload();

    FRig OneLit(Game.World, Config, true, false);
    TestTrue("One lit: revealed after the load", OneLit.Actor->AreSymbolsRevealed());
    TestEqual("One lit: Memory restored lit", OneLit.Memory->GetState(), ESymbol::Active);
    TestEqual("One lit: Accident idle", OneLit.Accident->GetState(), ESymbol::Idle);
    TestEqual("One lit: Coma idle", OneLit.Coma->GetState(), ESymbol::Idle);
    TestEqual("One lit: failed attempts kept", OneLit.Puzzle->GetFailedAttempts(), 1);
    TestEqual("One lit: no reveal event on a load", OneLit.Listener->RevealedCount, 0);
    AdvanceTimers(Game.World, 0.1f);
    TestEqual("One lit: still lit after the restore event", OneLit.Memory->GetState(), ESymbol::Active);
    TestFalse("One lit: the lit symbol cannot be pressed", Press(OneLit.Memory));
    TestTrue("One lit: the next symbol can", Press(OneLit.Accident));
    TestEqual("Two lit before saving", OneLit.CountIn(ESymbol::Active), 2);
    OneLit.Destroy();
    SaveAndReload();

    FRig TwoLit(Game.World, Config);
    TestEqual("Two lit: both restored", TwoLit.CountIn(ESymbol::Active), 2);
    TestEqual("Two lit: Coma idle", TwoLit.Coma->GetState(), ESymbol::Idle);
    TestFalse("Two lit: door shut", TwoLit.Actor->IsDoorOpen());
    TestTrue("Two lit: wrong press is impossible, finish it", Press(TwoLit.Coma));
    TestTrue("Two lit: solved", TwoLit.Puzzle->IsSolved());
    TestEqual("Two lit: solved event", TwoLit.Listener->SolvedCount, 1);
    TwoLit.Destroy();
    SaveAndReload();
    Game.Pressure->ResetPressure();

    UWWNSSubtitleSubsystem* Subtitles = Game.GameInstance->GetSubsystem<UWWNSSubtitleSubsystem>();
    if (Subtitles)
    {
        Subtitles->ClearAllSubtitles();
    }
    FRig Solved(Game.World, Config);
    TestTrue("Solved: restored solved", Solved.Puzzle->IsSolved());
    TestTrue("Solved: symbols connected", Solved.AllIn(ESymbol::Connected));
    TestTrue("Solved: door already open", Solved.Actor->IsDoorOpen());
    TestEqual("Solved: door in its open place", Solved.DoorTravel(), 120.0, 0.01);
    TestFalse("Solved: symbols cannot be used", Solved.AnyUsable());
    AdvanceTimers(Game.World, 0.1f);
    AdvanceTimers(Game.World, 5.0f);
    TestEqual("Solved: no solved event again", Solved.Listener->SolvedCount, 0);
    TestEqual("Solved: no door event again", Solved.Listener->DoorOpenedCount, 0);
    if (Subtitles)
    {
        TestFalse("Solved: the voices do not replay", Subtitles->GetCurrentSubtitle().IsValid());
    }
    ForcePress(Solved.Memory);
    TestEqual("Solved: no pressure from a restored puzzle", Game.Pressure->GetCurrentPressure(), 0.0f);
    Solved.Destroy();

    Tracking->ResetProgress();
    FRig NewGame(Game.World, Config);
    TestTrue("New game after a solved save: hidden again", NewGame.AllIn(ESymbol::Hidden));
    TestFalse("New game after a solved save: door shut", NewGame.Actor->IsDoorOpen());
    TestEqual("New game after a solved save: unsolved", NewGame.Puzzle->GetState(), EWWNSPuzzleState::Unsolved);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorCollapseTest, "WordsWeNeverSaid.SymbolDoor.WrongSymbolAtHighPressure", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorCollapseTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    FScopedPressureSettings Settings(true);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    UTEST_NOT_NULL("Pressure subsystem", Game.Pressure);

    UWWNSSymbolPuzzleConfig* Config = MakeConfig();
    FRig Rig(Game.World, Config);
    Press(Rig.Memory);
    Game.Pressure->SetPressure(96.0f);
    TestFalse("Not collapsing at 96", Game.Pressure->IsCollapsing());

    TestTrue("Wrong symbol at 96", Press(Rig.Coma));
    TestEqual("Pressure reaches 100", Game.Pressure->GetCurrentPressure(), 100.0f);
    TestEqual("Critical fired", Game.Listener->CriticalCount, 1);
    TestTrue("Collapse started", Game.Pressure->IsCollapsing());
    TestEqual("The failure was counted", Rig.Puzzle->GetFailedAttempts(), 1);
    TestEqual("The sequence was reset", Rig.Puzzle->GetCompletedSteps().Num(), 0);
    TestFalse("Not solved", Rig.Puzzle->IsSolved());
    TestFalse("No symbol usable during the collapse", Rig.AnyUsable());
    Rig.Destroy();

    Game.World->InitializeActorsForPlay(FURL());
    TestFalse("Level start ends the collapse", Game.Pressure->IsCollapsing());
    TestEqual("Level start resets pressure", Game.Pressure->GetCurrentPressure(), 0.0f);

    FRig Again(Game.World, Config);
    TestEqual("After the restart: in progress", Again.Puzzle->GetState(), EWWNSPuzzleState::InProgress);
    TestTrue("After the restart: all idle", Again.AllIn(ESymbol::Idle));
    TestEqual("After the restart: failed attempt kept", Again.Puzzle->GetFailedAttempts(), 1);
    TestFalse("After the restart: not rejecting", Again.Actor->IsRejecting());
    Press(Again.Coma);
    TestEqual("After the restart: a wrong symbol adds pressure again", Game.Pressure->GetCurrentPressure(), 5.0f);
    AdvanceTimers(Game.World, 1.0f);
    Press(Again.Memory);
    Press(Again.Accident);
    Press(Again.Coma);
    TestTrue("After the restart: solvable", Again.Puzzle->IsSolved());
    TestTrue("After the restart: door opens", Again.Actor->IsDoorOpen());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSSymbolDoorSetupTest, "WordsWeNeverSaid.SymbolDoor.IncompleteSetup", WWNSSymbolDoorTests::Flags)
bool FWWNSSymbolDoorSetupTest::RunTest(const FString& Parameters)
{
    using namespace WWNSSymbolDoorTests;
    AddExpectedError(TEXT("has no Config"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("has no PuzzleID"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("has an empty Sequence"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("no symbol has StepID"), EAutomationExpectedErrorFlags::Contains, 0);

    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);

    AWWNSSymbolSequencePuzzle* Bare = Game.World->SpawnActor<AWWNSSymbolSequencePuzzle>();
    AWWNSPuzzleSymbol* Lone = SpawnSymbol(Game.World, MemoryStep);
    Bare->Symbols = { nullptr, Lone };
    Lone->DispatchBeginPlay();
    Bare->DispatchBeginPlay();
    TestEqual("No config: symbols still shown", Lone->GetState(), ESymbol::Idle);
    Press(Lone);
    AdvanceTimers(Game.World, 1.0f);
    TestFalse("No config: cannot be solved", Bare->GetPuzzle()->IsSolved());
    TestEqual("No config: no pressure", Game.Pressure->GetCurrentPressure(), 0.0f);
    UWWNSSymbolDoorTestListener* Listener = NewObject<UWWNSSymbolDoorTestListener>(Bare);
    Listener->Listen(Bare);
    Bare->OpenDoor();
    TestTrue("No door: opening still completes", Bare->IsDoorOpen());
    TestEqual("No door: opened event still fires", Listener->DoorOpenedCount, 1);

    AWWNSPuzzleSymbol* Alone = SpawnSymbol(Game.World, MemoryStep);
    Alone->DispatchBeginPlay();
    TestTrue("A symbol with no puzzle can be pressed", Press(Alone));
    TestEqual("A symbol with no puzzle stays idle", Alone->GetState(), ESymbol::Idle);

    UWWNSSymbolPuzzleConfig* Partial = MakeConfig();
    Partial->PuzzleID = TEXT("Test.Partial");
    AWWNSSymbolSequencePuzzle* Missing = Game.World->SpawnActor<AWWNSSymbolSequencePuzzle>();
    AWWNSPuzzleSymbol* OnlyMemory = SpawnSymbol(Game.World, MemoryStep);
    Missing->Config = Partial;
    Missing->Symbols = { OnlyMemory };
    OnlyMemory->DispatchBeginPlay();
    Missing->DispatchBeginPlay();
    Press(OnlyMemory);
    TestEqual("Missing symbols: the present one still lights", OnlyMemory->GetState(), ESymbol::Active);
    TestFalse("Missing symbols: not solved", Missing->GetPuzzle()->IsSolved());
    return true;
}

namespace WWNSProgressionTests
{
    using namespace WWNSSymbolDoorTests;

    const FName SolvedFlag(TEXT("Test.DoorSolved"));
    const FName OpenedFlag(TEXT("Test.DoorOpened"));

    AWWNSProgressionController* SpawnController(UWorld* World, AWWNSSymbolSequencePuzzle* Puzzle, bool bBeginPlay = true)
    {
        AWWNSProgressionController* Controller = World->SpawnActor<AWWNSProgressionController>();
        Controller->SymbolPuzzle = Puzzle;
        Controller->PuzzleSolvedFlag = SolvedFlag;
        Controller->DoorOpenedFlag = OpenedFlag;
        // Tests must not write the real save slot.
        Controller->bSaveWhenDoorOpens = false;
        if (bBeginPlay)
        {
            Controller->DispatchBeginPlay();
        }
        return Controller;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSProgressionDoorTest, "WordsWeNeverSaid.Progression.DoorFlagsAndEvents", WWNSSymbolDoorTests::Flags)
bool FWWNSProgressionDoorTest::RunTest(const FString& Parameters)
{
    using namespace WWNSProgressionTests;
    AddExpectedError(TEXT("No game viewport was found"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("Script Msg called by"), EAutomationExpectedErrorFlags::Contains, 0);
    FScopedPressureSettings Settings(false);
    FDoorTestGame Game;
    UTEST_NOT_NULL("World", Game.World);
    UStoryProgressionSubsystem* Story = Game.GameInstance->GetSubsystem<UStoryProgressionSubsystem>();
    UTEST_NOT_NULL("Story", Story);

    UWWNSSymbolPuzzleConfig* Config = MakeConfig();
    FWWNSSymbolPuzzleLine Line;
    Line.Text = FText::FromString(TEXT("Just listen..."));
    Line.Seconds = 2.0f;
    Config->SolvedLines = { Line };
    FRig Rig(Game.World, Config, false);
    // The controller starts before the puzzle, as it may in a level.
    AWWNSProgressionController* Controller = SpawnController(Game.World, Rig.Actor);
    Rig.BeginPlay();
    UWWNSProgressionTestListener* Listener = NewObject<UWWNSProgressionTestListener>(Controller);
    Listener->Listen(Controller);
    AdvanceTimers(Game.World, 0.1f);

    TestFalse("No flags before solving", Story->HasStoryFlag(SolvedFlag) || Story->HasStoryFlag(OpenedFlag));
    TestFalse("Door not opened before solving", Controller->IsDoorOpened());

    Press(Rig.Memory);
    Press(Rig.Accident);
    TestFalse("Two symbols do not count", Story->HasStoryFlag(SolvedFlag));
    Press(Rig.Coma);
    TestTrue("Solved flag set", Story->HasStoryFlag(SolvedFlag));
    TestEqual("Solved event once", Listener->SolvedCount, 1);
    TestFalse("Door flag waits for the door", Story->HasStoryFlag(OpenedFlag));
    TestFalse("Not opened during the voices", Controller->IsDoorOpened());
    TestEqual("No door event during the voices", Listener->DoorOpenedCount, 0);

    AdvanceTimers(Game.World, 2.1f);
    TestTrue("Door open", Rig.Actor->IsDoorOpen());
    TestTrue("Door flag set", Story->HasStoryFlag(OpenedFlag));
    TestTrue("Controller reports the door opened", Controller->IsDoorOpened());
    TestEqual("Door event once", Listener->DoorOpenedCount, 1);
    TestEqual("Solved event still once", Listener->SolvedCount, 1);

    Controller->Destroy();
    TestTrue("Flags outlive the controller", Story->HasStoryFlag(SolvedFlag) && Story->HasStoryFlag(OpenedFlag));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSProgressionLoadTest, "WordsWeNeverSaid.Progression.DoorAlreadyOpen", WWNSSymbolDoorTests::Flags)
bool FWWNSProgressionLoadTest::RunTest(const FString& Parameters)
{
    using namespace WWNSProgressionTests;
    FScopedPressureSettings Settings(false);

    // A puzzle solved and opened before any controller listened (e.g. a save
    // from before the flags existed): the flags are recorded, no events.
    {
        FDoorTestGame Game;
        UStoryProgressionSubsystem* Story = Game.GameInstance->GetSubsystem<UStoryProgressionSubsystem>();
        FRig Rig(Game.World, MakeConfig());
        Press(Rig.Memory);
        Press(Rig.Accident);
        Press(Rig.Coma);
        AdvanceTimers(Game.World, 0.1f);
        TestTrue("Door open without a controller", Rig.Actor->IsDoorOpen());

        AWWNSProgressionController* Controller = SpawnController(Game.World, Rig.Actor);
        UWWNSProgressionTestListener* Listener = NewObject<UWWNSProgressionTestListener>(Controller);
        Listener->Listen(Controller);
        TestFalse("Not synced in the same frame", Story->HasStoryFlag(OpenedFlag));
        AdvanceTimers(Game.World, 0.1f);
        TestTrue("Solved flag recorded from the puzzle", Story->HasStoryFlag(SolvedFlag));
        TestTrue("Door flag recorded from the puzzle", Story->HasStoryFlag(OpenedFlag));
        TestTrue("Controller reports the door opened", Controller->IsDoorOpened());
        TestEqual("No solved event on load", Listener->SolvedCount, 0);
        TestEqual("No door event on load", Listener->DoorOpenedCount, 0);
    }

    // Flags already set (restored from a save): reported at once.
    {
        FDoorTestGame Game;
        UStoryProgressionSubsystem* Story = Game.GameInstance->GetSubsystem<UStoryProgressionSubsystem>();
        Story->SetStoryFlag(OpenedFlag);
        FRig Rig(Game.World, MakeConfig());
        AWWNSProgressionController* Controller = SpawnController(Game.World, Rig.Actor);
        TestTrue("Saved door flag counts before the sync", Controller->IsDoorOpened());
    }

    // No flag names: events only.
    {
        FDoorTestGame Game;
        UStoryProgressionSubsystem* Story = Game.GameInstance->GetSubsystem<UStoryProgressionSubsystem>();
        FRig Rig(Game.World, MakeConfig());
        AWWNSProgressionController* Controller = SpawnController(Game.World, Rig.Actor, false);
        Controller->PuzzleSolvedFlag = NAME_None;
        Controller->DoorOpenedFlag = NAME_None;
        Controller->DispatchBeginPlay();
        UWWNSProgressionTestListener* Listener = NewObject<UWWNSProgressionTestListener>(Controller);
        Listener->Listen(Controller);
        Press(Rig.Memory);
        Press(Rig.Accident);
        Press(Rig.Coma);
        AdvanceTimers(Game.World, 0.1f);
        TestEqual("Events fire without flags", Listener->SolvedCount + Listener->DoorOpenedCount, 2);
        TestEqual("No flags recorded", Story->GetStoryFlags().Num(), 0);
        TestFalse("Without a flag the door never counts as opened", Controller->IsDoorOpened());
    }

    // No puzzle: a warning, nothing else.
    {
        AddExpectedError(TEXT("has no Symbol Puzzle"), EAutomationExpectedErrorFlags::Contains, 1);
        FDoorTestGame Game;
        AWWNSProgressionController* Controller = SpawnController(Game.World, nullptr);
        AdvanceTimers(Game.World, 0.1f);
        TestFalse("No puzzle: not opened", Controller->IsDoorOpened());
    }
    return true;
}

#endif
