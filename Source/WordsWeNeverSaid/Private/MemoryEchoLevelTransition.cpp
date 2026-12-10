
#include "MemoryEchoLevelTransition.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryEchoTrigger.h"
#include "StoryProgressionSubsystem.h"
#include "TimerManager.h"
#include "WWNSLog.h"

AMemoryEchoLevelTransition::AMemoryEchoLevelTransition()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
#if WITH_EDITORONLY_DATA
    if (UBillboardComponent* Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon")))
    {
        Icon->SetupAttachment(GetRootComponent());
    }
#endif
}

void AMemoryEchoLevelTransition::BeginPlay()
{
    Super::BeginPlay();

    for (AMemoryEchoTrigger* Trigger : Triggers)
    {
        if (Trigger)
        {
            Trigger->OnEchoFinished.AddUniqueDynamic(this, &AMemoryEchoLevelTransition::HandleEchoFinished);
        }
    }
}

void AMemoryEchoLevelTransition::HandleEchoFinished(AMemoryEchoTrigger* /*Trigger*/)
{
    int32 Played = 0;
    for (const AMemoryEchoTrigger* Trigger : Triggers)
    {
        if (Trigger && Trigger->HasPlayed() && !Trigger->IsEchoBusy())
        {
            ++Played;
        }
    }

    UE_LOG(LogWWNSProgression, Log, TEXT("%s: %d of %d memories played."), *GetName(), Played, Triggers.Num());
    if (Played == Triggers.Num())
    {
        StartTransition();
    }
}

void AMemoryEchoLevelTransition::StartTransition()
{
    if (bStarted)
    {
        return;
    }
    bStarted = true;

    if (DelaySeconds > 0.0f)
    {
        GetWorldTimerManager().SetTimer(Timer, this, &AMemoryEchoLevelTransition::BeginFade, DelaySeconds, false);
    }
    else
    {
        BeginFade();
    }
}

void AMemoryEchoLevelTransition::BeginFade()
{
    if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
    {
        if (PC->PlayerCameraManager)
        {
            PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, FadeSeconds, FLinearColor::Black, false, true);
        }
        PC->SetIgnoreMoveInput(true);
        PC->SetIgnoreLookInput(true);
    }

    if (FadeSeconds > 0.0f)
    {
        GetWorldTimerManager().SetTimer(Timer, this, &AMemoryEchoLevelTransition::OpenNextLevel, FadeSeconds, false);
    }
    else
    {
        OpenNextLevel();
    }
}

void AMemoryEchoLevelTransition::OpenNextLevel()
{
    if (!StoryFlag.IsNone())
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UStoryProgressionSubsystem* Story = GI->GetSubsystem<UStoryProgressionSubsystem>())
            {
                Story->SetStoryFlag(StoryFlag);
            }
        }
    }

    if (NextLevel.IsNull())
    {
        UE_LOG(LogWWNSProgression, Warning, TEXT("%s: no NextLevel set."), *GetName());
        return;
    }

    UE_LOG(LogWWNSProgression, Log, TEXT("%s: opening %s."), *GetName(), *NextLevel.GetLongPackageName());
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, NextLevel);
}
