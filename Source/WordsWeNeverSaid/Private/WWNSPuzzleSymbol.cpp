#include "WWNSPuzzleSymbol.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WWNSCollision.h"
#include "WWNSGameUserSettings.h"

#define LOCTEXT_NAMESPACE "WWNSPuzzleSymbol"

AWWNSPuzzleSymbol::AWWNSPuzzleSymbol()
{
    PrimaryActorTick.bCanEverTick = false;

    Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
    RootComponent = Plate;
    Plate->SetMobility(EComponentMobility::Movable);
    Plate->SetRelativeScale3D(FVector(0.02, 0.4, 0.3));
    Plate->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Plate->SetCollisionResponseToAllChannels(ECR_Ignore);
    Plate->SetCollisionResponseToChannel(ECC_WWNSInteractable, ECR_Block);
    Plate->SetCanEverAffectNavigation(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlateMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (PlateMesh.Succeeded())
    {
        Plate->SetStaticMesh(PlateMesh.Object);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlateSurface(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (PlateSurface.Succeeded())
    {
        Plate->SetMaterial(0, PlateSurface.Object);
    }

    Glyph = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Glyph"));
    Glyph->SetupAttachment(Plate);
    Glyph->SetUsingAbsoluteScale(true);
    Glyph->SetRelativeLocation(FVector(60.0, 0.0, 0.0));
    Glyph->SetHorizontalAlignment(EHTA_Center);
    Glyph->SetVerticalAlignment(EVRTA_TextCenter);
    Glyph->SetWorldSize(6.0f);
    Glyph->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Plate);
    Glow->SetUsingAbsoluteScale(true);
    Glow->SetRelativeLocation(FVector(1000.0, 0.0, 0.0));
    Glow->SetIntensityUnits(ELightUnits::Unitless);
    Glow->SetIntensity(0.0f);
    Glow->SetAttenuationRadius(120.0f);
    Glow->SetCastShadows(false);

    Label = LOCTEXT("DefaultLabel", "?");
    Prompt = LOCTEXT("DefaultPrompt", "Touch");
}

void AWWNSPuzzleSymbol::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RefreshLook();
    ShowColor(IdleColor, false);
}

void AWWNSPuzzleSymbol::BeginPlay()
{
    Super::BeginPlay();
    RefreshLook();
    PlateMaterial = Plate->CreateDynamicMaterialInstance(0);
    ApplyState();
}

void AWWNSPuzzleSymbol::SetState(EWWNSSymbolState NewState)
{
    if (State == NewState)
    {
        return;
    }
    const EWWNSSymbolState OldState = State;
    State = NewState;
    ApplyState();
    OnStateChanged.Broadcast(this, NewState, OldState);
}

bool AWWNSPuzzleSymbol::IsFlickering() const
{
    const UWorld* World = GetWorld();
    return World && World->GetTimerManager().IsTimerActive(FlickerTimer);
}

bool AWWNSPuzzleSymbol::CanInteract_Implementation(AActor* InteractingActor) const
{
    return State == EWWNSSymbolState::Idle && !bInputLocked;
}

void AWWNSPuzzleSymbol::Interact_Implementation(AActor* InteractingActor)
{
    if (State == EWWNSSymbolState::Idle && !bInputLocked)
    {
        OnPressed.Broadcast(this);
    }
}

FText AWWNSPuzzleSymbol::GetInteractionPrompt_Implementation() const
{
    return Prompt;
}

void AWWNSPuzzleSymbol::RefreshLook()
{
    Glyph->SetText(Label);
}

void AWWNSPuzzleSymbol::ApplyState()
{
    const bool bHidden = State == EWWNSSymbolState::Hidden;
    SetActorHiddenInGame(bHidden);
    SetActorEnableCollision(!bHidden);

    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().ClearTimer(FlickerTimer);
    }
    bFlickerOn = true;
    ShowColor(GetStateColor(), State != EWWNSSymbolState::Idle && !bHidden);

    if (State == EWWNSSymbolState::Rejected && World && FlickerInterval > 0.0f)
    {
        const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
        if (!Settings || !Settings->bReduceFlashing)
        {
            World->GetTimerManager().SetTimer(FlickerTimer, this, &AWWNSPuzzleSymbol::ToggleFlicker, FlickerInterval, true);
        }
    }
}

void AWWNSPuzzleSymbol::ShowColor(const FColor& Color, bool bGlow)
{
    Glyph->SetTextRenderColor(Color);
    Glow->SetLightColor(FLinearColor(Color));
    Glow->SetIntensity(bGlow ? GlowIntensity : 0.0f);
    if (PlateMaterial)
    {
        const FLinearColor Surface = bGlow ? FMath::Lerp(PlateColor, FLinearColor(Color), PlateTint) : PlateColor;
        PlateMaterial->SetVectorParameterValue(TEXT("Color"), Surface);
    }
}

void AWWNSPuzzleSymbol::ToggleFlicker()
{
    bFlickerOn = !bFlickerOn;
    ShowColor(bFlickerOn ? RejectedColor : IdleColor, bFlickerOn);
}

FColor AWWNSPuzzleSymbol::GetStateColor() const
{
    switch (State)
    {
    case EWWNSSymbolState::Active:
        return ActiveColor;
    case EWWNSSymbolState::Rejected:
        return RejectedColor;
    case EWWNSSymbolState::Connected:
        return ConnectedColor;
    default:
        return IdleColor;
    }
}

#undef LOCTEXT_NAMESPACE
