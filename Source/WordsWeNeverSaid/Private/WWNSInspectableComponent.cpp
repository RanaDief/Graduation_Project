#include "WWNSInspectableComponent.h"

#include "WWNSInspectionComponent.h"
#include "WWNSInteractionComponent.h"
#include "WWNSLog.h"

#define LOCTEXT_NAMESPACE "WWNSInteraction"

UWWNSInspectableComponent::UWWNSInspectableComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    Prompt = LOCTEXT("InspectPrompt", "Inspect");
}

void UWWNSInspectableComponent::BeginPlay()
{
    Super::BeginPlay();

    if (bMakeOwnerTraceable)
    {
        UWWNSInteractionComponent::MakeActorTraceable(GetOwner());
    }
}

bool UWWNSInspectableComponent::CanInteract_Implementation(AActor* InteractingActor) const
{
    return bCanBeInspected
        && InteractingActor
        && InteractingActor->FindComponentByClass<UWWNSInspectionComponent>() != nullptr;
}

void UWWNSInspectableComponent::Interact_Implementation(AActor* InteractingActor)
{
    if (UWWNSInspectionComponent* Inspection = InteractingActor
        ? InteractingActor->FindComponentByClass<UWWNSInspectionComponent>() : nullptr)
    {
        Inspection->BeginInspection(this);
    }
}

FText UWWNSInspectableComponent::GetInteractionPrompt_Implementation() const
{
    return Prompt;
}

void UWWNSInspectableComponent::NotifyInspectionFinished()
{
    if (bHasBeenInspected)
    {
        return;
    }
    bHasBeenInspected = true;

    UE_LOG(LogWWNSInteraction, Log, TEXT("Inspected for the first time: %s (clue '%s')"),
        *GetNameSafe(GetOwner()), *ClueID.ToString());

    OnInspected.Broadcast(GetOwner(), ClueID);
}

#undef LOCTEXT_NAMESPACE
