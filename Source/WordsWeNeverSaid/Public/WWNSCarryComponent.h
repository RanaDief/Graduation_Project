#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNSCarryComponent.generated.h"

class UPrimitiveComponent;
class UWWNSCarryableComponent;
class UWWNSPlacementTargetComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnCarryItem,
    AActor*, Item);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnCarryPlacement,
    AActor*, Item,
    UWWNSPlacementTargetComponent*, Target);

/**
 * Lets the player hold one puzzle object and put it on a placement target.
 * Docs/Gameplay/Player-Character-Plan.md §4.4.
 *
 * The held object is attached in front of the camera with collision off and
 * first-person rendering on, so it neither pushes the player nor clips into
 * walls. While carrying, the interaction component hands focus and Interact
 * here: aiming at a target that accepts the item and pressing Interact
 * places it; a target that refuses it reports a rejection and the item stays
 * in hand; anywhere else, the item goes back to its last resting place.
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSCarryComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UWWNSCarryComponent();

    /** How far the player can aim to place, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry", meta = (ClampMin = "10.0"))
    float PlacementRange = 250.0f;

    /** How far below the view centre the item is held, in cm. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry")
    float HoldDrop = 12.0f;

    UPROPERTY(BlueprintAssignable, Category = "Carry")
    FOnCarryItem OnPickedUp;

    UPROPERTY(BlueprintAssignable, Category = "Carry")
    FOnCarryPlacement OnPlaced;

    UPROPERTY(BlueprintAssignable, Category = "Carry")
    FOnCarryPlacement OnRejected;

    /** The item went back to its last resting place. */
    UPROPERTY(BlueprintAssignable, Category = "Carry")
    FOnCarryItem OnReturned;

    UFUNCTION(BlueprintCallable, Category = "Carry")
    bool PickUp(UWWNSCarryableComponent* Item);

    /** Place on the aimed target if it accepts the item, otherwise put it back. */
    UFUNCTION(BlueprintCallable, Category = "Carry")
    void PlaceOrReturn();

    /** Put the held item back where it last rested, wherever the player aims. */
    UFUNCTION(BlueprintCallable, Category = "Carry")
    void PutBack();

    UFUNCTION(BlueprintPure, Category = "Carry")
    bool IsCarrying() const { return Carried.IsValid(); }

    UFUNCTION(BlueprintPure, Category = "Carry")
    UWWNSCarryableComponent* GetCarried() const { return Carried.Get(); }

    UFUNCTION(BlueprintPure, Category = "Carry")
    UWWNSPlacementTargetComponent* GetAimedTarget() const { return AimedTarget.Get(); }

    /** "Place", "Put back", or the refusal text; for the reticle. */
    UFUNCTION(BlueprintPure, Category = "Carry")
    FText GetPrompt() const;

    /** Seconds since the last rejected placement (large if none). */
    UFUNCTION(BlueprintPure, Category = "Carry")
    float GetSecondsSinceRejection() const;

    /** Called by the interaction component on its timer while carrying. */
    void UpdatePlacementAim();

protected:

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    void Release(const FTransform& RestTransform);

    struct FSavedPrimitive
    {
        TWeakObjectPtr<UPrimitiveComponent> Primitive;
        ECollisionEnabled::Type Collision = ECollisionEnabled::NoCollision;
        bool bSimulatePhysics = false;
        EFirstPersonPrimitiveType FirstPersonType = EFirstPersonPrimitiveType::None;
    };

    TArray<FSavedPrimitive> Saved;
    TWeakObjectPtr<UWWNSCarryableComponent> Carried;
    TWeakObjectPtr<UWWNSPlacementTargetComponent> AimedTarget;
    double LastRejectionTime = -1000.0;
};
