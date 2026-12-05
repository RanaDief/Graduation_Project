#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MemoryEchoDataAsset.h"
#include "MemoryEchoSubsystem.h"
#include "Misc/ScopeExit.h"
#include "WWNSEmotionalPressureSubsystem.h"
#include "WWNSPressureSettings.h"
#include "WWNSPressureTestListener.h"
#include "WWNSPuzzleComponent.h"

namespace
{
    constexpr EAutomationTestFlags PressureTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

    struct FPressureTestGame
    {
        UGameInstance* GameInstance = nullptr;
        UWorld* World = nullptr;
        UWWNSEmotionalPressureSubsystem* Pressure = nullptr;
        UWWNSPressureTestListener* Listener = nullptr;

        FPressureTestGame()
        {
            GameInstance = NewObject<UGameInstance>(GEngine);
            GameInstance->AddToRoot();
            GameInstance->InitializeStandalone();
            World = GameInstance->GetWorld();
            Pressure = GameInstance->GetSubsystem<UWWNSEmotionalPressureSubsystem>();
            Listener = NewObject<UWWNSPressureTestListener>();
            Listener->AddToRoot();
            if (Pressure)
            {
                Listener->Listen(Pressure);
            }
        }

        ~FPressureTestGame()
        {
            Listener->RemoveFromRoot();
            GameInstance->Shutdown();
            if (World)
            {
                GEngine->DestroyWorldContext(World);
                World->DestroyWorld(false);
            }
            GameInstance->RemoveFromRoot();
        }
    };

    struct FScopedPressureSettings
    {
        UWWNSPressureSettings* Settings = GetMutableDefault<UWWNSPressureSettings>();
        bool bReturnToCheckpoint = Settings->bReturnToCheckpointAtMaximum;
        float FadeSeconds = Settings->CollapseFadeSeconds;
        float Medium = Settings->MediumThreshold;
        float High = Settings->HighThreshold;

        FScopedPressureSettings(bool bInReturnToCheckpoint)
        {
            Settings->bReturnToCheckpointAtMaximum = bInReturnToCheckpoint;
            Settings->CollapseFadeSeconds = 0.0f;
            Settings->MediumThreshold = 40.0f;
            Settings->HighThreshold = 70.0f;
        }

        ~FScopedPressureSettings()
        {
            Settings->bReturnToCheckpointAtMaximum = bReturnToCheckpoint;
            Settings->CollapseFadeSeconds = FadeSeconds;
            Settings->MediumThreshold = Medium;
            Settings->HighThreshold = High;
        }
    };

    using EStage = EWWNSPressureStage;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSPressureStagesTest, "WordsWeNeverSaid.Pressure.StagesAndEvents", PressureTestFlags)
bool FWWNSPressureStagesTest::RunTest(const FString& Parameters)
{
    FScopedPressureSettings Settings( false);
    FPressureTestGame Game;
    UTEST_NOT_NULL("Pressure subsystem exists in a game instance", Game.Pressure);
    UWWNSEmotionalPressureSubsystem& P = *Game.Pressure;
    UWWNSPressureTestListener& L = *Game.Listener;

    TestEqual("Starts at 0", P.GetCurrentPressure(), 0.0f);
    TestEqual("Starts Low", P.GetStage(), EStage::Low);

    P.AddPressure(30.0f, TEXT("A"));
    TestEqual("30 is Low", P.GetStage(), EStage::Low);
    TestEqual("Change event fired", L.ChangedCount, 1);
    TestEqual("Source passed through", L.LastSource, FName(TEXT("A")));
    TestEqual("No stage event inside Low", L.StageChanges.Num(), 0);

    P.AddPressure(10.0f);
    TestEqual("40 is Medium (threshold inclusive)", P.GetStage(), EStage::Medium);
    P.AddPressure(29.0f);
    TestEqual("69 is still Medium", P.GetStage(), EStage::Medium);
    P.AddPressure(1.0f);
    TestEqual("70 is High", P.GetStage(), EStage::High);
    UTEST_EQUAL("Two upward stage events", L.StageChanges.Num(), 2);
    TestTrue("Low -> Medium", L.StageChanges[0] == TPair<EStage, EStage>(EStage::Medium, EStage::Low));
    TestTrue("Medium -> High", L.StageChanges[1] == TPair<EStage, EStage>(EStage::High, EStage::Medium));

    P.ReducePressure(40.0f);
    TestEqual("High down to 30", P.GetCurrentPressure(), 30.0f);
    UTEST_EQUAL("Skipping Medium on the way down is one event", L.StageChanges.Num(), 3);
    TestTrue("High -> Low", L.StageChanges[2] == TPair<EStage, EStage>(EStage::Low, EStage::High));

    P.AddPressure(-100.0f);
    TestEqual("Negative add clamps at 0", P.GetCurrentPressure(), 0.0f);

    const int32 ChangesBefore = L.ChangedCount;
    P.AddPressure(0.0f);
    P.ReducePressure(5.0f);
    TestEqual("No event when the value does not change", L.ChangedCount, ChangesBefore);

    P.SetPressure(250.0f);
    TestEqual("Set clamps at 100", P.GetCurrentPressure(), 100.0f);
    TestEqual("100 is Maximum", P.GetStage(), EStage::Maximum);
    TestEqual("Critical fired once", L.CriticalCount, 1);
    TestFalse("Escalation only: no collapse when the checkpoint switch is off", P.IsCollapsing());

    P.AddPressure(10.0f);
    TestEqual("Staying at 100 does not fire critical again", L.CriticalCount, 1);
    P.ReducePressure(10.0f);
    TestEqual("90 is High", P.GetStage(), EStage::High);
    P.AddPressure(10.0f);
    TestEqual("Reaching 100 again fires critical again", L.CriticalCount, 2);

    P.ResetPressure();
    TestEqual("Reset to 0", P.GetCurrentPressure(), 0.0f);
    TestEqual("Reset to Low", P.GetStage(), EStage::Low);

    Settings.Settings->MediumThreshold = 20.0f;
    TestEqual("Custom Medium threshold", UWWNSEmotionalPressureSubsystem::GetStageForPressure(25.0f), EStage::Medium);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSPressurePuzzleTest, "WordsWeNeverSaid.Pressure.PuzzleFailureAndSolve", PressureTestFlags)
bool FWWNSPressurePuzzleTest::RunTest(const FString& Parameters)
{
    FScopedPressureSettings Settings(false);
    FPressureTestGame Game;
    UTEST_NOT_NULL("Pressure subsystem", Game.Pressure);
    UTEST_NOT_NULL("World", Game.World);

    AActor* Owner = Game.World->SpawnActor<AActor>();
    UTEST_NOT_NULL("Puzzle owner spawned", Owner);
    UWWNSPuzzleComponent* Puzzle = NewObject<UWWNSPuzzleComponent>(Owner);
    Puzzle->PuzzleID = TEXT("Test.PressurePuzzle");
    Puzzle->PressurePerFailure = 5.0f;
    Puzzle->MaxFailurePressure = 15.0f;
    Puzzle->PressureReliefOnSolve = 10.0f;
    Puzzle->RegisterComponent();

    Puzzle->Fail();
    TestEqual("One failure adds PressurePerFailure", Game.Pressure->GetCurrentPressure(), 5.0f);
    TestEqual("Source is the puzzle ID", Game.Listener->LastSource, Puzzle->PuzzleID);
    Puzzle->Fail();
    Puzzle->Fail();
    Puzzle->Fail();
    TestEqual("MaxFailurePressure caps the total", Game.Pressure->GetCurrentPressure(), 15.0f);

    Puzzle->Solve();
    TestTrue("Solved", Puzzle->IsSolved());
    TestEqual("Solving relieves PressureReliefOnSolve", Game.Pressure->GetCurrentPressure(), 5.0f);
    Puzzle->Solve();
    Puzzle->Fail();
    TestEqual("A solved puzzle changes nothing", Game.Pressure->GetCurrentPressure(), 5.0f);

    UWWNSPuzzleComponent* Capped = NewObject<UWWNSPuzzleComponent>(Owner);
    Capped->PuzzleID = TEXT("Test.CappedPuzzle");
    Capped->PressurePerFailure = 5.0f;
    Capped->MaxFailurePressure = 10.0f;
    Capped->RegisterComponent();
    Capped->Fail();
    Capped->Fail();
    Capped->Fail();
    TestEqual("Cap reached before the reload", Game.Pressure->GetCurrentPressure(), 15.0f);

    Game.Pressure->ResetPressure();
    AActor* ReloadedOwner = Game.World->SpawnActor<AActor>();
    UWWNSPuzzleComponent* Reloaded = NewObject<UWWNSPuzzleComponent>(ReloadedOwner);
    Reloaded->PuzzleID = Capped->PuzzleID;
    Reloaded->PressurePerFailure = 5.0f;
    Reloaded->MaxFailurePressure = 10.0f;
    Reloaded->RegisterComponent();
    ReloadedOwner->DispatchBeginPlay();
    TestEqual("Reloaded puzzle keeps its failed attempts", Reloaded->GetFailedAttempts(), 3);
    Reloaded->Fail();
    TestEqual("Reloaded puzzle can add pressure again", Game.Pressure->GetCurrentPressure(), 5.0f);
    Reloaded->Fail();
    Reloaded->Fail();
    TestEqual("Reloaded puzzle is capped again", Game.Pressure->GetCurrentPressure(), 10.0f);
    Game.Pressure->SetPressure(5.0f);

    UWWNSPuzzleComponent* Quiet = NewObject<UWWNSPuzzleComponent>(Owner);
    Quiet->PuzzleID = TEXT("Test.QuietPuzzle");
    Quiet->RegisterComponent();
    Quiet->Fail();
    TestEqual("PressurePerFailure 0 adds nothing", Game.Pressure->GetCurrentPressure(), 5.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSPressureMemoryTest, "WordsWeNeverSaid.Pressure.MemoryActivation", PressureTestFlags)
bool FWWNSPressureMemoryTest::RunTest(const FString& Parameters)
{
    FScopedPressureSettings Settings(false);
    FPressureTestGame Game;
    UMemoryEchoSubsystem* Memories = Game.GameInstance->GetSubsystem<UMemoryEchoSubsystem>();
    UTEST_NOT_NULL("Pressure subsystem", Game.Pressure);
    UTEST_NOT_NULL("Memory subsystem", Memories);

    UMemoryEchoDataAsset* Intense = NewObject<UMemoryEchoDataAsset>(GetTransientPackage());
    Intense->MemoryID = TEXT("Test.IntenseMemory");
    Intense->PressureDelta = 12.0f;

    TestTrue("Memory activates", Memories->ActivateMemory(Intense));
    TestEqual("Memory PressureDelta applied", Game.Pressure->GetCurrentPressure(), 12.0f);
    TestEqual("Source is the memory ID", Game.Listener->LastSource, Intense->MemoryID);
    TestFalse("Already played", Memories->ActivateMemory(Intense));
    TestEqual("A memory that does not play adds nothing", Game.Pressure->GetCurrentPressure(), 12.0f);

    UMemoryEchoDataAsset* Calming = NewObject<UMemoryEchoDataAsset>(GetTransientPackage());
    Calming->MemoryID = TEXT("Test.CalmingMemory");
    Calming->PressureDelta = -5.0f;
    TestTrue("Calming memory activates", Memories->ActivateMemory(Calming));
    TestEqual("Negative PressureDelta calms", Game.Pressure->GetCurrentPressure(), 7.0f);

    UMemoryEchoDataAsset* Echo = NewObject<UMemoryEchoDataAsset>(GetTransientPackage());
    Echo->MemoryID = TEXT("Test.PlainEcho");
    const int32 ChangesBefore = Game.Listener->ChangedCount;
    TestTrue("Plain echo activates", Memories->ActivateMemory(Echo));
    TestEqual("An echo without PressureDelta is safe to explore", Game.Listener->ChangedCount, ChangesBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSPressureCollapseTest, "WordsWeNeverSaid.Pressure.CollapseAndLevelStart", PressureTestFlags)
bool FWWNSPressureCollapseTest::RunTest(const FString& Parameters)
{
    FScopedPressureSettings Settings( true);
    FPressureTestGame Game;
    UTEST_NOT_NULL("Pressure subsystem", Game.Pressure);
    UWWNSEmotionalPressureSubsystem& P = *Game.Pressure;

    P.SetPressure(100.0f);
    TestEqual("Critical fired", Game.Listener->CriticalCount, 1);
    TestTrue("Collapse started", P.IsCollapsing());
    P.ReducePressure(50.0f);
    TestEqual("Changes are ignored while collapsing", P.GetCurrentPressure(), 100.0f);

    Game.World->InitializeActorsForPlay(FURL());
    TestFalse("Level start ends the collapse", P.IsCollapsing());
    TestEqual("Level start resets pressure", P.GetCurrentPressure(), 0.0f);
    TestEqual("Level start resets the stage", P.GetStage(), EStage::Low);

    P.SetPressure(100.0f);
    TestEqual("Can collapse again after the reload", Game.Listener->CriticalCount, 2);
    P.ResetPressure();
    TestFalse("ResetPressure cancels a collapse", P.IsCollapsing());
    TestEqual("ResetPressure sets 0", P.GetCurrentPressure(), 0.0f);
    return true;
}

#endif
