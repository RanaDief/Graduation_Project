#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "WWNSPlacementTargetComponent.generated.h"

class UWWNSCarryableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnPlacementItem,
    AActor*, Item,
    FName, ItemID);

/**
 * A place where a carried object can be put down, e.g. a spot on a shelf.
 * Docs/Gameplay/Player-Character-Plan.md §4.4.
 *
 * Add it to the actor the player aims at (shelf, table, frame hook) and move
 * it to where the item's pivot should end up; the item snaps to this
 * component's location and rotation. Puzzles listen to OnItemPlaced and
 * OnItemRemoved to know what is where.
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSPlacementTargetComponent : public USceneComponent
{
    GENERATED_BODY()

public:

    UWWNSPlacementTargetComponent();

    /** Items allowed here, by their ItemID. Empty accepts any carryable item. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
    TArray<FName> AcceptedItemIDs;

    /** How close to this spot the player must aim on the owner, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "1.0"))
    float AimRadius = 40.0f;

    /** Once a correct item is placed it cannot be picked up again. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement")
    bool bLockWhenFilled = false;

    UPROPERTY(BlueprintAssignable, Category = "Placement")
    FOnPlacementItem OnItemPlaced;

    UPROPERTY(BlueprintAssignable, Category = "Placement")
    FOnPlacementItem OnItemRemoved;

    /** The player tried to put an item here that it does not accept. */
    UPROPERTY(BlueprintAssignable, Category = "Placement")
    FOnPlacementItem OnItemRejected;

    UFUNCTION(BlueprintPure, Category = "Placement")
    bool Accepts(FName ItemID) const;

    UFUNCTION(BlueprintPure, Category = "Placement")
    bool IsOccupied() const { return Occupant.IsValid(); }

    UFUNCTION(BlueprintPure, Category = "Placement")
    AActor* GetOccupant() const;

    /** Called by the carry component. */
    void SetOccupant(UWWNSCarryableComponent* Item);
    void ClearOccupant();
    void NotifyRejected(UWWNSCarryableComponent* Item);

private:

    TWeakObjectPtr<UWWNSCarryableComponent> Occupant;
};
