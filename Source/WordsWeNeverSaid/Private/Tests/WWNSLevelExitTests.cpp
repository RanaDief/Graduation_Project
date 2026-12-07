#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "StoryProgressionSubsystem.h"
#include "WWNSInteractable.h"
#include "WWNSInteractableComponent.h"
#include "WWNSLevelExit.h"
#include "WWNSLevelExitTestListener.h"
#include "WWNSSubtitleSubsystem.h"
#include "WWNSTestGame.h"

namespace WWNSLevelExitTests
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

    using namespace WWNSTests;

    const FName DoorFlag(TEXT("Test.CorridorUnlocked"));
    const FName OtherFlag(TEXT("Test.Other"));
    const FName DoneFlag(TEXT("Test.LevelComplete"));
    const TCHAR* NoGameModeWarning = TEXT("the game mode is not AWWNS_GameMode");

    struct FExitTestGame : FPressureTestGame
    {
        UStoryProgressionSubsystem* Story = nullptr;

        FExitTestGame()
        {
            if (World)
            {
                World->InitializeActorsForPlay(FURL());
            }
            Story = GameInstance->GetSubsystem<UStoryProgressionSubsystem>();
        }
    };

    struct FRig
    {
        AWWNSLevelExit* Exit = nullptr;
        UWWNSLevelExitTestListener* Listener = nullptr;

        FRig(UWorld* World, TArray<FName> RequiredFlags, float FadeSeconds, float HoldSeconds)
        {
            Exit = World->SpawnActor<AWWNSLevelExit>();
            Exit->RequiredFlags = MoveTemp(RequiredFlags);
            Exit->CompletedFlag = DoneFlag;
            Exit->FadeSeconds = FadeSeconds;
            Exit->HoldSeconds = HoldSeconds;
            Listener = NewObject<UWWNSLevelExitTestListener>(Exit);
            Listener->Listen(Exit);
            Exit->DispatchBeginPlay();
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSLevelExitRefusedTest, "WordsWeNeverSaid.LevelExit.RefusedUntilFlagsSet", WWNSLevelExitTests::Flags)
bool FWWNSLevelExitRefusedTest::RunTest(const FString& Parameters)
{
    using namespace WWNSLevelExitTests;

    FExitTestGame Game;
    if (!TestNotNull(TEXT("story subsystem"), Game.Story))
    {
        return false;
    }
    FRig Rig(Game.World, { DoorFlag, OtherFlag }, 2.0f, 1.0f);
    Rig.Exit->RefusedLine = FText::FromString(TEXT("It will not open."));

    TestFalse(TEXT("cannot exit with no flag"), Rig.Exit->CanExit());
    TestEqual(TEXT("two flags missing"), Rig.Exit->GetMissingFlags().Num(), 2);
    TestFalse(TEXT("exit refused with no flag"), Rig.Exit->TryExit());
    TestEqual(TEXT("refused once"), Rig.Listener->RefusedCount, 1);

    Game.Story->SetStoryFlag(DoorFlag);
    TestFalse(TEXT("cannot exit with one of two flags"), Rig.Exit->CanExit());
    TestEqual(TEXT("one flag missing"), Rig.Exit->GetMissingFlags().Num(), 1);
    TestFalse(TEXT("exit refused with one of two flags"), Rig.Exit->TryExit());
    TestEqual(TEXT("refused twice"), Rig.Listener->RefusedCount, 2);

    AdvanceTimers(Game.World, 10.0f);
    TestEqual(TEXT("never started"), Rig.Listener->StartedCount, 0);
    TestEqual(TEXT("never finished"), Rig.Listener->FinishedCount, 0);
    TestFalse(TEXT("not exiting"), Rig.Exit->IsExiting());
    TestFalse(TEXT("completed flag not set"), Game.Story->HasStoryFlag(DoneFlag));
    TestTrue(TEXT("still usable after a refusal"), IWWNSInteractable::Execute_CanInteract(Rig.Exit->GetInteractable(), nullptr));

    if (UWWNSSubtitleSubsystem* Subtitles = Game.GameInstance->GetSubsystem<UWWNSSubtitleSubsystem>())
    {
        Subtitles->ClearAllSubtitles();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSLevelExitSequenceTest, "WordsWeNeverSaid.LevelExit.FadeThenComplete", WWNSLevelExitTests::Flags)
bool FWWNSLevelExitSequenceTest::RunTest(const FString& Parameters)
{
    using namespace WWNSLevelExitTests;

    AddExpectedError(NoGameModeWarning, EAutomationExpectedErrorFlags::Contains, 1);

    FExitTestGame Game;
    if (!TestNotNull(TEXT("story subsystem"), Game.Story))
    {
        return false;
    }
    FRig Rig(Game.World, { DoorFlag }, 2.0f, 1.0f);
    Game.Story->SetStoryFlag(DoorFlag);

    TestTrue(TEXT("can exit once the flag is set"), Rig.Exit->CanExit());
    IWWNSInteractable::Execute_Interact(Rig.Exit->GetInteractable(), nullptr);

    TestEqual(TEXT("started by the interaction"), Rig.Listener->StartedCount, 1);
    TestTrue(TEXT("exiting"), Rig.Exit->IsExiting());
    TestFalse(TEXT("not usable while exiting"), IWWNSInteractable::Execute_CanInteract(Rig.Exit->GetInteractable(), nullptr));
    TestFalse(TEXT("a second exit does nothing"), Rig.Exit->TryExit());
    TestEqual(TEXT("still started once"), Rig.Listener->StartedCount, 1);

    AdvanceTimers(Game.World, 2.5f);
    TestEqual(TEXT("not finished during the hold"), Rig.Listener->FinishedCount, 0);
    TestFalse(TEXT("completed flag waits for the fade"), Game.Story->HasStoryFlag(DoneFlag));

    AdvanceTimers(Game.World, 1.0f);
    TestEqual(TEXT("finished after fade and hold"), Rig.Listener->FinishedCount, 1);
    TestTrue(TEXT("completed flag set"), Game.Story->HasStoryFlag(DoneFlag));
    TestTrue(TEXT("has exited"), Rig.Exit->HasExited());

    AdvanceTimers(Game.World, 10.0f);
    TestFalse(TEXT("cannot exit twice"), Rig.Exit->TryExit());
    TestEqual(TEXT("finished once"), Rig.Listener->FinishedCount, 1);
    TestEqual(TEXT("never refused"), Rig.Listener->RefusedCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSLevelExitInstantTest, "WordsWeNeverSaid.LevelExit.NoConditionsNoFade", WWNSLevelExitTests::Flags)
bool FWWNSLevelExitInstantTest::RunTest(const FString& Parameters)
{
    using namespace WWNSLevelExitTests;

    AddExpectedError(NoGameModeWarning, EAutomationExpectedErrorFlags::Contains, 1);

    FExitTestGame Game;
    if (!TestNotNull(TEXT("story subsystem"), Game.Story))
    {
        return false;
    }
    FRig Rig(Game.World, { NAME_None }, 0.0f, 0.0f);
    Rig.Exit->CompletedFlag = NAME_None;

    TestTrue(TEXT("an empty flag name is not a condition"), Rig.Exit->CanExit());
    TestTrue(TEXT("exit accepted"), Rig.Exit->TryExit());
    TestEqual(TEXT("started"), Rig.Listener->StartedCount, 1);
    TestEqual(TEXT("finished at once"), Rig.Listener->FinishedCount, 1);
    TestTrue(TEXT("has exited"), Rig.Exit->HasExited());
    TestEqual(TEXT("no flag recorded"), Game.Story->GetStoryFlags().Num(), 0);
    return true;
}

#endif
