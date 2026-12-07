#include "WWNSLevelExit.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "StoryProgressionSubsystem.h"
#include "TimerManager.h"
#include "WWNSCollision.h"
#include "WWNSInteractableComponent.h"
#include "WWNSLog.h"
#include "WWNSSubtitleSubsystem.h"
#include "WWNS_GameMode.h"

#define LOCTEXT_NAMESPACE "WWNSLevelExit"

AWWNSLevelExit::AWWNSLevelExit()
{
    PrimaryActorTick.bCanEverTick = false;

    InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
    InteractionVolume->SetBoxExtent(FVector(10.0, 55.0, 110.0));
    InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionVolume->SetCollisionResponseToChannel(ECC_WWNSInteractable, ECR_Block);
    InteractionVolume->SetCanEverAffectNavigation(false);
    RootComponent = InteractionVolume;

    Interactable = CreateDefaultSubobject<UWWNSInteractableComponent>(TEXT("Interactable"));
    Interactable->Prompt = LOCTEXT("OpenPrompt", "Open");
    Interactable->bMakeOwnerTraceable = false;
}

void AWWNSLevelExit::BeginPlay()
{
    Super::BeginPlay();
    Interactable->OnInteracted.AddDynamic(this, &AWWNSLevelExit::HandleInteracted);
}

void AWWNSLevelExit::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Interactable->OnInteracted.RemoveAll(this);
    GetWorldTimerManager().ClearTimer(ExitTimer);
    if (bExiting && !bExited)
    {
        ReleasePlayer();
    }
    Super::EndPlay(EndPlayReason);
}

bool AWWNSLevelExit::CanExit() const
{
    return !bExiting && !bExited && GetMissingFlags().Num() == 0;
}

TArray<FName> AWWNSLevelExit::GetMissingFlags() const
{
    TArray<FName> Missing;
    const UStoryProgressionSubsystem* Story = GetStory();
    for (const FName& Flag : RequiredFlags)
    {
        if (!Flag.IsNone() && (!Story || !Story->HasStoryFlag(Flag)))
        {
            Missing.Add(Flag);
        }
    }
    return Missing;
}

bool AWWNSLevelExit::TryExit()
{
    if (bExiting || bExited)
    {
        return false;
    }

    const TArray<FName> Missing = GetMissingFlags();
    if (Missing.Num() > 0)
    {
        UE_LOG(LogWWNSProgression, Log, TEXT("Level exit %s refused: %d required flag(s) not set, first '%s'."),
            *GetName(), Missing.Num(), *Missing[0].ToString());
        if (!RefusedLine.IsEmpty())
        {
            const UGameInstance* GameInstance = GetGameInstance();
            if (UWWNSSubtitleSubsystem* Subtitles = GameInstance ? GameInstance->GetSubsystem<UWWNSSubtitleSubsystem>() : nullptr)
            {
                Subtitles->ShowSubtitle(RefusedLine, 0.0f, RefusedSpeaker);
            }
        }
        OnExitRefused.Broadcast(this);
        return false;
    }

    bExiting = true;
    Interactable->SetEnabled(false);
    UE_LOG(LogWWNSProgression, Log, TEXT("Level exit %s: fading out for %.1fs."), *GetName(), FadeSeconds);

    FreezePlayer();
    if (APlayerController* Controller = FrozenController.Get())
    {
        if (Controller->PlayerCameraManager)
        {
            Controller->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, FadeSeconds, FadeColor, true, true);
        }
    }
    OnExitStarted.Broadcast(this);

    const float Wait = FadeSeconds + HoldSeconds;
    if (Wait > 0.0f)
    {
        GetWorldTimerManager().SetTimer(ExitTimer, this, &AWWNSLevelExit::FinishExit, Wait, false);
    }
    else
    {
        FinishExit();
    }
    return true;
}

UStoryProgressionSubsystem* AWWNSLevelExit::GetStory() const
{
    const UGameInstance* GameInstance = GetGameInstance();
    return GameInstance ? GameInstance->GetSubsystem<UStoryProgressionSubsystem>() : nullptr;
}

void AWWNSLevelExit::FreezePlayer()
{
    APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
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

void AWWNSLevelExit::ReleasePlayer()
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

void AWWNSLevelExit::FinishExit()
{
    if (!bExiting || bExited)
    {
        return;
    }
    bExited = true;

    UStoryProgressionSubsystem* Story = GetStory();
    if (Story && !CompletedFlag.IsNone() && !Story->HasStoryFlag(CompletedFlag))
    {
        Story->SetStoryFlag(CompletedFlag);
    }

    const UWorld* World = GetWorld();
    AWWNS_GameMode* GameMode = World ? World->GetAuthGameMode<AWWNS_GameMode>() : nullptr;
    if (GameMode)
    {
        GameMode->CompleteLevel(NextLevel);
    }
    else
    {
        UE_LOG(LogWWNSProgression, Warning, TEXT("Level exit %s: the game mode is not AWWNS_GameMode, so the level was not completed or saved."), *GetName());
    }
    OnExitFinished.Broadcast(this);

    if (NextLevel.IsNull() && !LevelWhenNoNextLevel.IsNull())
    {
        UE_LOG(LogWWNSProgression, Log, TEXT("Level exit %s: no next level, opening %s."), *GetName(), *LevelWhenNoNextLevel.GetLongPackageName());
        UGameplayStatics::OpenLevelBySoftObjectPtr(this, LevelWhenNoNextLevel);
    }
    else if (NextLevel.IsNull() && GameMode)
    {
        UE_LOG(LogWWNSProgression, Warning, TEXT("Level exit %s: nothing to open after the fade; the screen stays faded."), *GetName());
    }
}

void AWWNSLevelExit::HandleInteracted(AActor* InteractingActor)
{
    TryExit();
}

#undef LOCTEXT_NAMESPACE
