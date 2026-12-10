
#include "WWNSLightingPresetController.h"

#include "Components/BillboardComponent.h"
#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "WWNSLog.h"

namespace
{
    const TCHAR* LightingPresetCommand = TEXT("wwns.LightingPreset");
}

AWWNSLightingPresetController::AWWNSLightingPresetController()
{
    PrimaryActorTick.bCanEverTick = false;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

#if WITH_EDITORONLY_DATA
    if (UBillboardComponent* Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon")))
    {
        Icon->SetupAttachment(Root);
    }
#endif
}

void AWWNSLightingPresetController::SetActorShown(AActor* Actor, bool bShow, bool bMarkDirty)
{
    if (!Actor)
    {
        return;
    }
    if (bMarkDirty)
    {
        Actor->Modify();
    }

    if (APostProcessVolume* Volume = Cast<APostProcessVolume>(Actor))
    {
        Volume->bEnabled = bShow;
    }

    // Component visibility is what takes a light out of the scene, in the
    // editor as well as in game; hidden-in-game covers meshes in play.
    TInlineComponentArray<USceneComponent*> Components(Actor);
    for (USceneComponent* Component : Components)
    {
        if (bMarkDirty)
        {
            Component->Modify();
        }
        Component->SetVisibility(bShow, false);
    }
    Actor->SetActorHiddenInGame(!bShow);
}

bool AWWNSLightingPresetController::ApplyPreset(int32 Index)
{
    if (!Presets.IsValidIndex(Index))
    {
        UE_LOG(LogWWNSUI, Warning, TEXT("Lighting preset %d does not exist (%d presets)."), Index, Presets.Num());
        return false;
    }

    const UWorld* World = GetWorld();
    const bool bEditorWorld = World && !World->IsGameWorld();

    // Actors in the chosen preset win over the same actor in another preset.
    TSet<AActor*> Shown;
    for (AActor* Actor : Presets[Index].Actors)
    {
        if (Actor)
        {
            Shown.Add(Actor);
        }
    }

    TSet<AActor*> Done;
    for (const FWWNSLightingPreset& Preset : Presets)
    {
        for (AActor* Actor : Preset.Actors)
        {
            if (Actor && !Done.Contains(Actor))
            {
                Done.Add(Actor);
                SetActorShown(Actor, Shown.Contains(Actor), bEditorWorld);
            }
        }
    }

    // Shared scenery: hidden only by the active preset.
    TSet<AActor*> Hidden;
    for (AActor* Actor : Presets[Index].HideActors)
    {
        if (Actor)
        {
            Hidden.Add(Actor);
        }
    }
    for (const FWWNSLightingPreset& Preset : Presets)
    {
        for (AActor* Actor : Preset.HideActors)
        {
            if (Actor && !Done.Contains(Actor))
            {
                Done.Add(Actor);
                SetActorShown(Actor, !Hidden.Contains(Actor), bEditorWorld);
            }
        }
    }

    ActivePreset = Index;
    const FWWNSLightingPreset& Active = Presets[Index];
    UE_LOG(LogWWNSUI, Log, TEXT("Lighting preset %d: %s (%d actors)"), Index, *Active.Name.ToString(), Shown.Num());

#if !UE_BUILD_SHIPPING
    if (bShowPresetName && World && World->IsGameWorld() && GEngine)
    {
        const FString Label = Active.DisplayName.IsEmpty() ? Active.Name.ToString() : Active.DisplayName.ToString();
        GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 2.5f, FColor::White,
            FString::Printf(TEXT("Lighting: %s  (%d/%d)"), *Label, Index + 1, Presets.Num()));
    }
#endif

    OnPresetChanged.Broadcast(Index, Active.Name);
    return true;
}

int32 AWWNSLightingPresetController::FindPreset(FName Name) const
{
    for (int32 i = 0; i < Presets.Num(); ++i)
    {
        if (Presets[i].Name.IsEqual(Name, ENameCase::IgnoreCase))
        {
            return i;
        }
    }
    return INDEX_NONE;
}

bool AWWNSLightingPresetController::ApplyPresetByName(FName Name)
{
    const int32 Index = FindPreset(Name);
    if (Index == INDEX_NONE)
    {
        UE_LOG(LogWWNSUI, Warning, TEXT("No lighting preset called %s."), *Name.ToString());
        return false;
    }
    return ApplyPreset(Index);
}

void AWWNSLightingPresetController::NextPreset()
{
    if (Presets.Num() > 0)
    {
        ApplyPreset((ActivePreset + 1) % Presets.Num());
    }
}

void AWWNSLightingPresetController::PreviousPreset()
{
    if (Presets.Num() > 0)
    {
        ApplyPreset((ActivePreset - 1 + Presets.Num()) % Presets.Num());
    }
}

FName AWWNSLightingPresetController::GetActivePresetName() const
{
    return Presets.IsValidIndex(ActivePreset) ? Presets[ActivePreset].Name : NAME_None;
}

void AWWNSLightingPresetController::BeginPlay()
{
    Super::BeginPlay();

    if (Presets.Num() > 0)
    {
        ApplyPreset(FMath::Clamp(ActivePreset, 0, Presets.Num() - 1));
    }

    if (bAllowRuntimeSwitching)
    {
        // Wait a tick so the player controller exists.
        GetWorldTimerManager().SetTimerForNextTick(this, &AWWNSLightingPresetController::BindKeys);
    }

    IConsoleManager& Console = IConsoleManager::Get();
    if (!Console.FindConsoleObject(LightingPresetCommand))
    {
        ConsoleCommand = Console.RegisterConsoleCommand(
            LightingPresetCommand,
            TEXT("Switch the lighting preset: wwns.LightingPreset <name|index>. No argument lists the presets."),
            FConsoleCommandWithArgsDelegate::CreateUObject(this, &AWWNSLightingPresetController::HandleConsoleCommand),
            ECVF_Default);
    }
}

void AWWNSLightingPresetController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ConsoleCommand)
    {
        IConsoleManager::Get().UnregisterConsoleObject(ConsoleCommand, false);
        ConsoleCommand = nullptr;
    }
    Super::EndPlay(EndPlayReason);
}

void AWWNSLightingPresetController::BindKeys()
{
    APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC)
    {
        return;
    }
    EnableInput(PC);
    if (InputComponent)
    {
        if (NextPresetKey.IsValid())
        {
            InputComponent->BindKey(NextPresetKey, IE_Pressed, this, &AWWNSLightingPresetController::NextPreset);
        }
        if (PreviousPresetKey.IsValid())
        {
            InputComponent->BindKey(PreviousPresetKey, IE_Pressed, this, &AWWNSLightingPresetController::PreviousPreset);
        }
    }
}

void AWWNSLightingPresetController::HandleConsoleCommand(const TArray<FString>& Args)
{
    if (Args.Num() == 0)
    {
        for (int32 i = 0; i < Presets.Num(); ++i)
        {
            UE_LOG(LogWWNSUI, Display, TEXT("%s%d  %s  %s"), i == ActivePreset ? TEXT("* ") : TEXT("  "), i,
                *Presets[i].Name.ToString(), *Presets[i].DisplayName.ToString());
        }
        return;
    }

    if (Args[0].IsNumeric())
    {
        ApplyPreset(FCString::Atoi(*Args[0]));
    }
    else
    {
        ApplyPresetByName(FName(*Args[0]));
    }
}

#if WITH_EDITOR
void AWWNSLightingPresetController::GatherActorsFromFolders()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    Modify();
    for (FWWNSLightingPreset& Preset : Presets)
    {
        if (Preset.EditorFolder.IsNone())
        {
            continue;
        }
        const FString Folder = Preset.EditorFolder.ToString();
        Preset.Actors.Reset();
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            const FString Path = It->GetFolderPath().ToString();
            if (*It != this && (Path == Folder || Path.StartsWith(Folder + TEXT("/"))))
            {
                Preset.Actors.Add(*It);
            }
        }
        Preset.Actors.Sort([](const AActor& A, const AActor& B) { return A.GetActorLabel() < B.GetActorLabel(); });
    }

    if (Presets.Num() > 0)
    {
        ApplyPreset(FMath::Clamp(ActivePreset, 0, Presets.Num() - 1));
    }
}

void AWWNSLightingPresetController::ShowNextPresetInEditor()
{
    Modify();
    NextPreset();
}

void AWWNSLightingPresetController::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);

    const FName Property = Event.GetPropertyName();
    if (Property == GET_MEMBER_NAME_CHECKED(AWWNSLightingPresetController, ActivePreset) && Presets.Num() > 0)
    {
        ApplyPreset(FMath::Clamp(ActivePreset, 0, Presets.Num() - 1));
    }
}
#endif
