#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WWNS_PlayerController.h"
#include "WWNSInspectionComponent.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UWWNSInspectableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnInspectionChanged,
    AActor*, InspectedActor);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnObjectInspected,
    AActor*, InspectedActor,
    FName, ClueID);

/**
 * The player's inspection state. Docs/Gameplay/Player-Character-Plan.md §4.3,
 * architecture §11.
 *
 * BeginInspection hides the object in the world and shows a copy of its
 * meshes in front of the camera. The copy uses first-person rendering, so
 * walls and furniture never clip through it, while it keeps the room's
 * lighting. The controller switches to Inspection mode: walking and looking
 * stop, the mouse turns the object, the wheel zooms, and Exit puts it back.
 *
 * When an inspection ends, the object counts as inspected (once):
 * OnObjectInspected fires here and OnInspected fires on the object. Puzzles
 * listen to either. It fires after the player is back in Exploration, so a
 * memory it triggers does not play over the inspection view.
 */
UCLASS(ClassGroup = (WWNS), meta = (BlueprintSpawnableComponent))
class WORDSWENEVERSAID_API UWWNSInspectionComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UWWNSInspectionComponent();

    /** Degrees the object turns per unit of IA_InspectRotate input. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection", meta = (ClampMin = "0.01"))
    float RotationSpeed = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection")
    bool bInvertYaw = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection")
    bool bInvertPitch = false;

    /** Centimetres per wheel step. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection", meta = (ClampMin = "0.1"))
    float ZoomStep = 4.0f;

    /** Closest / farthest zoom, as a fraction of the starting distance. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection", meta = (ClampMin = "0.1"))
    float MinZoom = 0.6f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspection", meta = (ClampMin = "1.0"))
    float MaxZoom = 1.8f;

    UPROPERTY(BlueprintAssignable, Category = "Inspection")
    FOnInspectionChanged OnInspectionStarted;

    UPROPERTY(BlueprintAssignable, Category = "Inspection")
    FOnInspectionChanged OnInspectionEnded;

    /** First time each object finishes being inspected. */
    UPROPERTY(BlueprintAssignable, Category = "Inspection")
    FOnObjectInspected OnObjectInspected;

    /** Start inspecting. Fails if already inspecting or the object has no static meshes. */
    UFUNCTION(BlueprintCallable, Category = "Inspection")
    bool BeginInspection(UWWNSInspectableComponent* Inspectable);

    /** Put the object back and return to the previous mode. Bound to IA_InspectExit. */
    UFUNCTION(BlueprintCallable, Category = "Inspection")
    void EndInspection();

    UFUNCTION(BlueprintPure, Category = "Inspection")
    bool IsInspecting() const { return Current.IsValid(); }

    UFUNCTION(BlueprintPure, Category = "Inspection")
    UWWNSInspectableComponent* GetInspected() const { return Current.Get(); }

    /** Turn the object: X around the view's vertical axis, Y around its horizontal axis. */
    void Rotate(const FVector2D& Delta);

    /** Positive moves the object closer. */
    void Zoom(float Amount);

    /**
     * Closest an object of this radius can be held in front of the camera
     * before part of it is cut off by the near clip plane. First-person
     * rendering draws such objects scaled toward the eye, so the limit grows
     * as the camera's first-person scale shrinks. Shared with carrying.
     */
    static float GetMinHoldDistance(const UCameraComponent* ViewCamera, float Radius);

protected:

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

    void DestroyView();
    AWWNS_PlayerController* GetPlayerController() const;

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Pivot;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Copies;

    TWeakObjectPtr<UWWNSInspectableComponent> Current;
    TWeakObjectPtr<UCameraComponent> Camera;
    EWWNSControlMode PreviousMode = EWWNSControlMode::Exploration;
    bool bTargetWasHidden = false;
    float MinDistance = 10.0f;
    float BaseDistance = 40.0f;
    float Distance = 40.0f;
};
