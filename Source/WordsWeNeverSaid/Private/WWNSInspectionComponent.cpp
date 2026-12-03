#include "WWNSInspectionComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "WWNSInspectableComponent.h"
#include "WWNSInteractionComponent.h"
#include "WWNSLog.h"

UWWNSInspectionComponent::UWWNSInspectionComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

AWWNS_PlayerController* UWWNSInspectionComponent::GetPlayerController() const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    return Pawn ? Cast<AWWNS_PlayerController>(Pawn->GetController()) : nullptr;
}

bool UWWNSInspectionComponent::BeginInspection(UWWNSInspectableComponent* Inspectable)
{
    if (IsInspecting() || !Inspectable || !Inspectable->GetOwner())
    {
        return false;
    }

    UCameraComponent* ViewCamera = GetOwner()->FindComponentByClass<UCameraComponent>();
    if (!ViewCamera)
    {
        UE_LOG(LogWWNSInteraction, Warning, TEXT("%s has no camera; cannot inspect."), *GetNameSafe(GetOwner()));
        return false;
    }

    AActor* Target = Inspectable->GetOwner();
    TArray<UStaticMeshComponent*> Sources;
    Target->GetComponents(Sources);
    Sources.RemoveAll([](const UStaticMeshComponent* Mesh)
    {
        return !Mesh->IsVisible() || !Mesh->GetStaticMesh();
    });
    if (Sources.IsEmpty())
    {
        UE_LOG(LogWWNSInteraction, Warning, TEXT("%s has no visible static mesh to inspect."), *Target->GetName());
        return false;
    }

    // Hold the object at its own size; push big objects back until they fit.
    FBox Bounds(ForceInit);
    for (const UStaticMeshComponent* Mesh : Sources)
    {
        Bounds += Mesh->Bounds.GetBox();
    }
    const float Radius = Bounds.GetExtent().Size();
    MinDistance = GetMinHoldDistance(ViewCamera, Radius);
    BaseDistance = FMath::Clamp(FMath::Max3(Inspectable->InspectDistance, Radius * 2.2f, MinDistance), 10.0f, 400.0f);
    Distance = BaseDistance;

    Camera = ViewCamera;
    Pivot = NewObject<USceneComponent>(GetOwner(), TEXT("InspectionPivot"));
    Pivot->SetupAttachment(ViewCamera);
    Pivot->RegisterComponent();
    Pivot->SetRelativeLocation(FVector(Distance, 0.0f, 0.0f));

    // Keep the object's orientation as the player saw it: place each copy
    // relative to the bounds centre, in the camera's frame.
    const FTransform Reference(ViewCamera->GetComponentRotation(), Bounds.GetCenter());
    for (const UStaticMeshComponent* Source : Sources)
    {
        UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(GetOwner());
        Copy->SetMobility(EComponentMobility::Movable);
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->SetCastShadow(false);
        Copy->SetStaticMesh(Source->GetStaticMesh());
        for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
        {
            Copy->SetMaterial(Index, Source->GetMaterial(Index));
        }
        Copy->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Copy->SetupAttachment(Pivot);
        Copy->RegisterComponent();
        Copy->SetRelativeTransform(Source->GetComponentTransform().GetRelativeTransform(Reference));
        Copies.Add(Copy);
    }

    bTargetWasHidden = Target->IsHidden();
    Target->SetActorHiddenInGame(true);
    Current = Inspectable;

    if (AWWNS_PlayerController* PC = GetPlayerController())
    {
        PreviousMode = PC->GetControlMode();
        PC->SetControlMode(EWWNSControlMode::Inspection);
    }

    UE_LOG(LogWWNSInteraction, Log, TEXT("Inspecting %s at %.0f cm"), *Target->GetName(), Distance);
    OnInspectionStarted.Broadcast(Target);
    return true;
}

void UWWNSInspectionComponent::EndInspection()
{
    UWWNSInspectableComponent* Inspectable = Current.Get();
    if (!Inspectable)
    {
        return;
    }

    AActor* Target = Inspectable->GetOwner();
    DestroyView();
    if (Target)
    {
        Target->SetActorHiddenInGame(bTargetWasHidden);
    }
    Current.Reset();

    if (AWWNS_PlayerController* PC = GetPlayerController())
    {
        PC->SetControlMode(PreviousMode == EWWNSControlMode::Inspection ? EWWNSControlMode::Exploration : PreviousMode);
    }

    UE_LOG(LogWWNSInteraction, Log, TEXT("Finished inspecting %s"), *GetNameSafe(Target));
    OnInspectionEnded.Broadcast(Target);

    // Counted only after the player is back in control.
    if (!Inspectable->HasBeenInspected())
    {
        Inspectable->NotifyInspectionFinished();
        OnObjectInspected.Broadcast(Target, Inspectable->ClueID);
    }

    // Show the reticle state for whatever is in view now.
    if (UWWNSInteractionComponent* Interaction = GetOwner()->FindComponentByClass<UWWNSInteractionComponent>())
    {
        Interaction->RefreshFocus();
    }
}

float UWWNSInspectionComponent::GetMinHoldDistance(const UCameraComponent* ViewCamera, float Radius)
{
    // Keep the nearest point a few centimetres past the near plane, after
    // first-person scaling pulls it toward the eye.
    constexpr float Margin = 3.0f;
    const float Scale = ViewCamera && ViewCamera->bEnableFirstPersonScale
        ? FMath::Max(ViewCamera->FirstPersonScale, 0.01f) : 1.0f;
    return Radius + (GNearClippingPlane + Margin) / Scale;
}

void UWWNSInspectionComponent::Rotate(const FVector2D& Delta)
{
    UCameraComponent* ViewCamera = Camera.Get();
    if (!Pivot || !ViewCamera)
    {
        return;
    }

    const float Yaw = Delta.X * RotationSpeed * (bInvertYaw ? 1.0f : -1.0f);
    const float Pitch = Delta.Y * RotationSpeed * (bInvertPitch ? -1.0f : 1.0f);

    const FQuat Turn =
        FQuat(ViewCamera->GetUpVector(), FMath::DegreesToRadians(Yaw)) *
        FQuat(ViewCamera->GetRightVector(), FMath::DegreesToRadians(Pitch));
    Pivot->SetWorldRotation(Turn * Pivot->GetComponentQuat());
}

void UWWNSInspectionComponent::Zoom(float Amount)
{
    if (!Pivot)
    {
        return;
    }
    const float Closest = FMath::Max(BaseDistance * MinZoom, MinDistance);
    Distance = FMath::Clamp(Distance - Amount * ZoomStep, Closest, BaseDistance * MaxZoom);
    Pivot->SetRelativeLocation(FVector(Distance, 0.0f, 0.0f));
}

void UWWNSInspectionComponent::DestroyView()
{
    for (UStaticMeshComponent* Copy : Copies)
    {
        if (Copy)
        {
            Copy->DestroyComponent();
        }
    }
    Copies.Reset();
    if (Pivot)
    {
        Pivot->DestroyComponent();
        Pivot = nullptr;
    }
}

void UWWNSInspectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWWNSInspectableComponent* Inspectable = Current.Get())
    {
        if (AActor* Target = Inspectable->GetOwner())
        {
            Target->SetActorHiddenInGame(bTargetWasHidden);
        }
    }
    DestroyView();
    Current.Reset();
    Super::EndPlay(EndPlayReason);
}
