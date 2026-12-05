#include "WWNSCarryComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "WWNSCarryableComponent.h"
#include "WWNSInspectionComponent.h"
#include "WWNSInteractionComponent.h"
#include "WWNSLog.h"
#include "WWNSPlacementTargetComponent.h"

#define LOCTEXT_NAMESPACE "WWNSInteraction"

UWWNSCarryComponent::UWWNSCarryComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UWWNSCarryComponent::PickUp(UWWNSCarryableComponent* Item)
{
    if (IsCarrying() || !Item || Item->bIsCarried)
    {
        return false;
    }
    if (const UWWNSInspectionComponent* Inspection = GetOwner()->FindComponentByClass<UWWNSInspectionComponent>())
    {
        if (Inspection->IsInspecting())
        {
            return false;
        }
    }

    UCameraComponent* Camera = GetOwner()->FindComponentByClass<UCameraComponent>();
    AActor* ItemActor = Item->GetOwner();
    if (!Camera || !ItemActor)
    {
        return false;
    }

    if (UWWNSPlacementTargetComponent* Target = Item->RestTarget.Get())
    {
        if (Target->GetOccupant() == ItemActor)
        {
            Target->ClearOccupant();
        }
    }

    // No collision while held: it must not push the player or block traces.
    Saved.Reset();
    TArray<UPrimitiveComponent*> Primitives;
    ItemActor->GetComponents(Primitives);
    for (UPrimitiveComponent* Primitive : Primitives)
    {
        FSavedPrimitive& Entry = Saved.AddDefaulted_GetRef();
        Entry.Primitive = Primitive;
        Entry.Collision = Primitive->GetCollisionEnabled();
        Entry.bSimulatePhysics = Primitive->IsSimulatingPhysics();
        Entry.FirstPersonType = Primitive->FirstPersonPrimitiveType;

        Primitive->SetSimulatePhysics(false);
        Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Primitive->SetRenderCustomDepth(false);
        Primitive->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    }

    // Hold it below the view centre, keeping the rotation it had in the world.
    const FVector Pivot = ItemActor->GetActorLocation();
    const FBox Bounds = ItemActor->GetComponentsBoundingBox(true);
    const FVector Centre = Bounds.GetCenter();
    const float Hold = FMath::Max(Item->HoldDistance,
        UWWNSInspectionComponent::GetMinHoldDistance(Camera, Bounds.GetExtent().Size()));
    ItemActor->AttachToComponent(Camera, FAttachmentTransformRules::KeepWorldTransform);
    const FVector HoldPoint = Camera->GetComponentTransform().TransformPosition(
        FVector(Hold, 0.0f, -HoldDrop));
    ItemActor->SetActorLocation(HoldPoint + (Pivot - Centre));

    Carried = Item;
    Item->bIsCarried = true;
    Item->Carrier = this;
    AimedTarget.Reset();

    UE_LOG(LogWWNSInteraction, Log, TEXT("Picked up %s"), *ItemActor->GetName());
    OnPickedUp.Broadcast(ItemActor);
    return true;
}

void UWWNSCarryComponent::UpdatePlacementAim()
{
    AimedTarget.Reset();

    const UWWNSCarryableComponent* Item = Carried.Get();
    const UWWNSInteractionComponent* Interaction = GetOwner()->FindComponentByClass<UWWNSInteractionComponent>();
    if (!Item || !Interaction)
    {
        return;
    }

    FHitResult Hit;
    if (!Interaction->TraceFromView(ECC_Visibility, PlacementRange, Hit, { Item->GetOwner() }) || !Hit.GetActor())
    {
        return;
    }

    // The nearest free spot on the aimed actor, within its aim radius.
    TInlineComponentArray<UWWNSPlacementTargetComponent*> Targets(Hit.GetActor());
    float BestDistance = TNumericLimits<float>::Max();
    for (UWWNSPlacementTargetComponent* Target : Targets)
    {
        if (Target->IsOccupied())
        {
            continue;
        }
        const float Distance = FVector::Dist(Target->GetComponentLocation(), Hit.ImpactPoint);
        if (Distance <= Target->AimRadius && Distance < BestDistance)
        {
            BestDistance = Distance;
            AimedTarget = Target;
        }
    }
}

void UWWNSCarryComponent::PlaceOrReturn()
{
    UWWNSCarryableComponent* Item = Carried.Get();
    if (!Item)
    {
        return;
    }

    UpdatePlacementAim();
    AActor* ItemActor = Item->GetOwner();

    if (UWWNSPlacementTargetComponent* Target = AimedTarget.Get())
    {
        if (!Target->Accepts(Item->ItemID))
        {
            LastRejectionTime = GetWorld()->GetTimeSeconds();
            Target->NotifyRejected(Item);
            OnRejected.Broadcast(ItemActor, Target);
            return;
        }

        const FTransform Spot = Target->GetComponentTransform();
        Release(Spot);
        Item->RestTransform = Spot;
        Item->RestTarget = Target;
        Target->SetOccupant(Item);
        OnPlaced.Broadcast(ItemActor, Target);
        return;
    }

    // Not aiming at a spot: back to where it last rested, never lost.
    PutBack();
}

void UWWNSCarryComponent::PutBack()
{
    UWWNSCarryableComponent* Item = Carried.Get();
    if (!Item)
    {
        return;
    }
    AActor* ItemActor = Item->GetOwner();
    Release(Item->RestTransform);
    if (UWWNSPlacementTargetComponent* Home = Item->RestTarget.Get())
    {
        Home->SetOccupant(Item);
    }
    UE_LOG(LogWWNSInteraction, Log, TEXT("Put %s back"), *ItemActor->GetName());
    OnReturned.Broadcast(ItemActor);
}

void UWWNSCarryComponent::Release(const FTransform& RestTransform)
{
    UWWNSCarryableComponent* Item = Carried.Get();
    AActor* ItemActor = Item ? Item->GetOwner() : nullptr;
    if (!ItemActor)
    {
        Carried.Reset();
        return;
    }

    ItemActor->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    ItemActor->SetActorTransform(RestTransform, false, nullptr, ETeleportType::TeleportPhysics);

    for (const FSavedPrimitive& Entry : Saved)
    {
        if (UPrimitiveComponent* Primitive = Entry.Primitive.Get())
        {
            Primitive->SetFirstPersonPrimitiveType(Entry.FirstPersonType);
            Primitive->SetCollisionEnabled(Entry.Collision);
            Primitive->SetSimulatePhysics(Entry.bSimulatePhysics);
        }
    }
    Saved.Reset();

    Item->bIsCarried = false;
    Item->Carrier.Reset();
    Carried.Reset();
    AimedTarget.Reset();

    if (UWWNSInteractionComponent* Interaction = GetOwner()->FindComponentByClass<UWWNSInteractionComponent>())
    {
        Interaction->RefreshFocus();
    }
}

FText UWWNSCarryComponent::GetPrompt() const
{
    const UWWNSCarryableComponent* Item = Carried.Get();
    if (!Item)
    {
        return FText::GetEmpty();
    }
    if (GetSecondsSinceRejection() < 1.5f)
    {
        return LOCTEXT("RejectedPrompt", "It doesn't belong there");
    }
    if (const UWWNSPlacementTargetComponent* Target = AimedTarget.Get())
    {
        return LOCTEXT("PlacePrompt", "Place");
    }
    return LOCTEXT("PutBackPrompt", "Put back");
}

float UWWNSCarryComponent::GetSecondsSinceRejection() const
{
    return static_cast<float>(GetWorld()->GetTimeSeconds() - LastRejectionTime);
}

void UWWNSCarryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWWNSCarryableComponent* Item = Carried.Get())
    {
        Release(Item->RestTransform);
    }
    Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
