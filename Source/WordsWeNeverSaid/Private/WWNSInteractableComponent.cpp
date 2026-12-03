#include "WWNSInteractableComponent.h"

#include "WWNSInteractionComponent.h"
#include "WWNSLog.h"

#define LOCTEXT_NAMESPACE "WWNSInteraction"

UWWNSInteractableComponent::UWWNSInteractableComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    Prompt = LOCTEXT("GenericPrompt", "Interact");
}

void UWWNSInteractableComponent::BeginPlay()
{
    Super::BeginPlay();

    if (bMakeOwnerTraceable)
    {
        UWWNSInteractionComponent::MakeActorTraceable(GetOwner());
    }
}

bool UWWNSInteractableComponent::CanInteract_Implementation(AActor* /*InteractingActor*/) const
{
    return bEnabled;
}

void UWWNSInteractableComponent::OnFocused_Implementation(AActor* InteractingActor)
{
    OnFocusGained.Broadcast(InteractingActor);
}

void UWWNSInteractableComponent::OnUnfocused_Implementation(AActor* InteractingActor)
{
    OnFocusLost.Broadcast(InteractingActor);
}

void UWWNSInteractableComponent::Interact_Implementation(AActor* InteractingActor)
{
    if (!bEnabled)
    {
        return;
    }

    ++UseCount;
    if (bSingleUse)
    {
        bEnabled = false;
    }

    UE_LOG(LogWWNSInteraction, Log, TEXT("%s used (%d)"), *GetNameSafe(GetOwner()), UseCount);
    OnInteracted.Broadcast(InteractingActor);
}

FText UWWNSInteractableComponent::GetInteractionPrompt_Implementation() const
{
    return Prompt;
}

#undef LOCTEXT_NAMESPACE
