#include "WWNSPlacementTargetComponent.h"

#include "WWNSCarryableComponent.h"
#include "WWNSLog.h"

UWWNSPlacementTargetComponent::UWWNSPlacementTargetComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
#if WITH_EDITORONLY_DATA
    bVisualizeComponent = true;
#endif
}

bool UWWNSPlacementTargetComponent::Accepts(FName ItemID) const
{
    return AcceptedItemIDs.IsEmpty() || AcceptedItemIDs.Contains(ItemID);
}

AActor* UWWNSPlacementTargetComponent::GetOccupant() const
{
    const UWWNSCarryableComponent* Item = Occupant.Get();
    return Item ? Item->GetOwner() : nullptr;
}

void UWWNSPlacementTargetComponent::SetOccupant(UWWNSCarryableComponent* Item)
{
    Occupant = Item;
    if (Item)
    {
        UE_LOG(LogWWNSInteraction, Log, TEXT("%s placed on %s.%s"),
            *GetNameSafe(Item->GetOwner()), *GetNameSafe(GetOwner()), *GetName());
        OnItemPlaced.Broadcast(Item->GetOwner(), Item->ItemID);
    }
}

void UWWNSPlacementTargetComponent::ClearOccupant()
{
    UWWNSCarryableComponent* Item = Occupant.Get();
    Occupant.Reset();
    if (Item)
    {
        UE_LOG(LogWWNSInteraction, Log, TEXT("%s taken from %s.%s"),
            *GetNameSafe(Item->GetOwner()), *GetNameSafe(GetOwner()), *GetName());
        OnItemRemoved.Broadcast(Item->GetOwner(), Item->ItemID);
    }
}

void UWWNSPlacementTargetComponent::NotifyRejected(UWWNSCarryableComponent* Item)
{
    if (Item)
    {
        UE_LOG(LogWWNSInteraction, Log, TEXT("%s does not accept %s"),
            *GetName(), *GetNameSafe(Item->GetOwner()));
        OnItemRejected.Broadcast(Item->GetOwner(), Item->ItemID);
    }
}
