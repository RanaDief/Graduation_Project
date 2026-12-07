#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "WWNSPressureAudioSubsystem.h"
#include "WWNSTestGame.h"

namespace WWNSPressureAudioTests
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

    using namespace WWNSTests;

    FWWNSPressureAudioLayer MakeLayer(FName Name, float Start, float Full, float Volume, float PitchStart, float PitchFull)
    {
        FWWNSPressureAudioLayer Layer;
        Layer.LayerName = Name;
        Layer.StartPressure = Start;
        Layer.FullPressure = Full;
        Layer.VolumeAtFull = Volume;
        Layer.PitchAtStart = PitchStart;
        Layer.PitchAtFull = PitchFull;
        return Layer;
    }

    struct FScopedAudioLayers
    {
        UWWNSPressureSettings* Settings = GetMutableDefault<UWWNSPressureSettings>();
        TArray<FWWNSPressureAudioLayer> Layers = Settings->AudioLayers;
        float Rise = Settings->AudioRiseSeconds;
        float Fall = Settings->AudioFallSeconds;

        FScopedAudioLayers()
        {
            Settings->AudioLayers = {
                MakeLayer(TEXT("Breathing"), 40.0f, 80.0f, 0.8f, 1.0f, 1.2f),
                MakeLayer(TEXT("Heartbeat"), 70.0f, 100.0f, 1.0f, 1.0f, 1.5f),
            };
            Settings->AudioRiseSeconds = 4.0f;
            Settings->AudioFallSeconds = 8.0f;
        }

        ~FScopedAudioLayers()
        {
            Settings->AudioLayers = Layers;
            Settings->AudioRiseSeconds = Rise;
            Settings->AudioFallSeconds = Fall;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSPressureAudioCurveTest, "WordsWeNeverSaid.PressureAudio.LayerCurve", WWNSPressureAudioTests::Flags)
bool FWWNSPressureAudioCurveTest::RunTest(const FString& Parameters)
{
    using namespace WWNSPressureAudioTests;
    using FAudio = UWWNSPressureAudioSubsystem;

    const FWWNSPressureAudioLayer Layer = MakeLayer(TEXT("Test"), 40.0f, 80.0f, 0.8f, 1.0f, 1.2f);
    TestEqual(TEXT("silent at 0"), FAudio::GetLayerTargetVolume(Layer, 0.0f), 0.0f);
    TestEqual(TEXT("silent at the start pressure"), FAudio::GetLayerTargetVolume(Layer, 40.0f), 0.0f);
    TestEqual(TEXT("half way"), FAudio::GetLayerTargetVolume(Layer, 60.0f), 0.4f, 0.001f);
    TestEqual(TEXT("full at the full pressure"), FAudio::GetLayerTargetVolume(Layer, 80.0f), 0.8f, 0.001f);
    TestEqual(TEXT("no louder above it"), FAudio::GetLayerTargetVolume(Layer, 100.0f), 0.8f, 0.001f);
    TestEqual(TEXT("pitch at the start"), FAudio::GetLayerTargetPitch(Layer, 10.0f), 1.0f, 0.001f);
    TestEqual(TEXT("pitch half way"), FAudio::GetLayerTargetPitch(Layer, 60.0f), 1.1f, 0.001f);
    TestEqual(TEXT("pitch at full"), FAudio::GetLayerTargetPitch(Layer, 100.0f), 1.2f, 0.001f);

    const FWWNSPressureAudioLayer Step = MakeLayer(TEXT("Step"), 70.0f, 70.0f, 1.0f, 1.0f, 1.0f);
    TestEqual(TEXT("equal start and full: silent at it"), FAudio::GetLayerTargetVolume(Step, 70.0f), 0.0f);
    TestEqual(TEXT("equal start and full: full above it"), FAudio::GetLayerTargetVolume(Step, 71.0f), 1.0f);

    TestEqual(TEXT("rise is limited"), FAudio::StepVolume(0.0f, 1.0f, 1.0f, 0.5f, 4.0f, 8.0f), 0.125f, 0.001f);
    TestEqual(TEXT("fall is limited"), FAudio::StepVolume(1.0f, 0.0f, 1.0f, 0.5f, 4.0f, 8.0f), 0.9375f, 0.001f);
    TestEqual(TEXT("does not overshoot"), FAudio::StepVolume(0.45f, 0.5f, 1.0f, 1.0f, 4.0f, 8.0f), 0.5f, 0.001f);
    TestEqual(TEXT("no time, no change"), FAudio::StepVolume(0.2f, 1.0f, 1.0f, 0.0f, 4.0f, 8.0f), 0.2f, 0.001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWNSPressureAudioNoJumpTest, "WordsWeNeverSaid.PressureAudio.NoSuddenJumps", WWNSPressureAudioTests::Flags)
bool FWWNSPressureAudioNoJumpTest::RunTest(const FString& Parameters)
{
    using namespace WWNSPressureAudioTests;

    FScopedPressureSettings PressureSettings(false);
    FScopedAudioLayers AudioLayers;
    FPressureTestGame Game;
    UWWNSPressureAudioSubsystem* Audio = Game.GameInstance->GetSubsystem<UWWNSPressureAudioSubsystem>();
    if (!TestNotNull(TEXT("audio subsystem"), Audio) || !TestNotNull(TEXT("pressure subsystem"), Game.Pressure))
    {
        return false;
    }
    Audio->ReloadLayers();
    TestEqual(TEXT("two layers"), Audio->GetLayerCount(), 2);
    TestFalse(TEXT("idle at pressure 0"), Audio->IsTickable());

    Game.Pressure->SetPressure(30.0f, TEXT("Test"));
    Audio->Advance(1.0f);
    TestEqual(TEXT("breathing silent in Low"), Audio->GetLayerVolume(0), 0.0f);
    TestEqual(TEXT("heartbeat silent in Low"), Audio->GetLayerVolume(1), 0.0f);
    TestFalse(TEXT("idle again in Low"), Audio->IsTickable());

    Game.Pressure->SetPressure(100.0f, TEXT("Test"));
    TestTrue(TEXT("woken by the change"), Audio->IsTickable());
    TestEqual(TEXT("nothing changes before time passes"), Audio->GetLayerVolume(1), 0.0f);

    float Previous = 0.0f;
    float LargestStep = 0.0f;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Audio->Advance(1.0f / 60.0f);
        LargestStep = FMath::Max(LargestStep, Audio->GetLayerVolume(1) - Previous);
        Previous = Audio->GetLayerVolume(1);
    }
    TestTrue(TEXT("a jump from 30 to 100 rises a little per frame"), LargestStep <= 1.0f / 60.0f / 4.0f + 0.0005f);
    TestEqual(TEXT("a quarter of the way after 1 of 4 seconds"), Audio->GetLayerVolume(1), 0.25f, 0.01f);
    TestEqual(TEXT("breathing rises at its own scale"), Audio->GetLayerVolume(0), 0.2f, 0.01f);

    Audio->Advance(10.0f);
    TestEqual(TEXT("heartbeat full"), Audio->GetLayerVolume(1), 1.0f, 0.001f);
    TestEqual(TEXT("breathing full"), Audio->GetLayerVolume(0), 0.8f, 0.001f);
    TestEqual(TEXT("heartbeat pitch at full"), Audio->GetLayerPitch(1), 1.5f, 0.001f);

    Game.Pressure->SetPressure(0.0f, TEXT("Test"));
    Audio->Advance(1.0f);
    TestEqual(TEXT("falls slowly too"), Audio->GetLayerVolume(1), 0.875f, 0.01f);
    TestTrue(TEXT("still active while fading"), Audio->IsTickable());
    Audio->Advance(10.0f);
    TestEqual(TEXT("heartbeat silent again"), Audio->GetLayerVolume(1), 0.0f);
    TestEqual(TEXT("breathing silent again"), Audio->GetLayerVolume(0), 0.0f);
    TestFalse(TEXT("idle once silent"), Audio->IsTickable());
    TestFalse(TEXT("nothing playing without sounds"), Audio->IsLayerPlaying(0) || Audio->IsLayerPlaying(1));
    return true;
}

#endif
