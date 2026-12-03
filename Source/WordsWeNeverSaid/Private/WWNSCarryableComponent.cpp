#include "WWNSCarryableComponent.h"

#include "WWNSCarryComponent.h"
#include "WWNSInteractionComponent.h"
#include "WWNSLog.h"
#include "WWNSPlacementTargetComponent.h"

#define LOCTEXT_NAMESPACE "WWNSInteraction"

UWWNSCarryableComponent::UWWNSCarryableComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    Prompt = LOCTEXT("PickUpPrompt", "Pick up");
}

void UWWNSCarryableComponent::BeginPlay()
{
    Super::BeginPlay();

    AActor* Owner = GetOwner();
    if (USceneComponent* Root = Owner->GetRootComponent())
    {
        if (Root->Mobility != EComponentMobility::Movable)
        {
            UE_LOG(LogWWNSInteraction, Warning,
                TEXT("%s is carryable but not Movable; set its Mobility to Movable in the level."),
                *Owner->GetName());
            Root->SetMobility(EComponentMobility::Movable);
        }
    }

    if (bMakeOwnerTraceable)
    {
        UWWNSInteractionComponent::MakeActorTraceable(Owner);
    }

    RestTransform = Owner->GetActorTransform();

    if (StartingTargetActor)
    {
        if (UWWNSPlacementTargetComponent* Target =
            StartingTargetActor->FindComponentByClass<UWWNSPlacementTargetComponent>())
        {
            RestTarget = Target;
            RestTransform = Target->GetComponentTransform();
            Owner->SetActorTransform(RestTransform);
            Target->SetOccupant(this);
        }
    }
}

bool UWWNSCarryableComponent::CanInteract_Implementation(AActor* InteractingActor) const
{
    if (!bCanBePickedUp || bIsCarried || !InteractingActor)
    {
        return false;
    }

    // A correct item on a locking target stays there.
    if (const UWWNSPlacementTargetComponent* Target = RestTarget.Get())
    {
        if (Target->bLockWhenFilled && Target->GetOccupant() == GetOwner() && Target->Accepts(ItemID))
        {
            return false;
        }
    }

    const UWWNSCarryComponent* Carry = InteractingActor->FindComponentByClass<UWWNSCarryComponent>();
    return Carry && !Carry->IsCarrying();
}

void UWWNSCarryableComponent::Interact_Implementation(AActor* InteractingActor)
{
    if (UWWNSCarryComponent* Carry = InteractingActor
        ? InteractingActor->FindComponentByClass<UWWNSCarryComponent>() : nullptr)
    {
        Carry->PickUp(this);
    }
}

FText UWWNSCarryableComponent::GetInteractionPrompt_Implementation() const
{
    return Prompt;
}

#undef LOCTEXT_NAMESPACE
