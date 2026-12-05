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

    StartTransform = RestTransform;
    StartTarget = RestTarget;
}

bool UWWNSCarryableComponent::ReturnToStart()
{
    if (bIsCarried)
    {
        if (UWWNSCarryComponent* Holder = Carrier.Get())
        {
            Holder->PutBack();
        }
        if (bIsCarried)
        {
            return false;
        }
    }

    AActor* Owner = GetOwner();
    UWWNSPlacementTargetComponent* Current = RestTarget.Get();
    UWWNSPlacementTargetComponent* Start = StartTarget.Get();
    if (Current && Current != Start && Current->GetOccupant() == Owner)
    {
        Current->ClearOccupant();
    }

    Owner->SetActorTransform(StartTransform, false, nullptr, ETeleportType::ResetPhysics);
    RestTransform = StartTransform;
    RestTarget = Start;
    if (Start && Start->GetOccupant() != Owner)
    {
        Start->SetOccupant(this);
    }

    UE_LOG(LogWWNSInteraction, Log, TEXT("%s returned to its start"), *Owner->GetName());
    return true;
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
