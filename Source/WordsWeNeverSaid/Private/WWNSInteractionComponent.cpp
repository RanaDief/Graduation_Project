#include "WWNSInteractionComponent.h"

#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "WWNSCarryComponent.h"
#include "WWNSCollision.h"
#include "WWNSInteractable.h"
#include "WWNSLog.h"
#include "WWNS_PlayerController.h"

namespace
{
    TAutoConsoleVariable<bool> CVarInteractionDebug(
        TEXT("wwns.Interaction.Debug"),
        false,
        TEXT("Draw the interaction trace: green when focused, red when blocked, grey when nothing is hit."));
}

UWWNSInteractionComponent::UWWNSInteractionComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UWWNSInteractionComponent::BeginPlay()
{
    Super::BeginPlay();

    GetWorld()->GetTimerManager().SetTimer(
        TraceTimer, this, &UWWNSInteractionComponent::UpdateFocus, 1.0f / TraceRate, true);
}

void UWWNSInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorld()->GetTimerManager().ClearTimer(TraceTimer);
    ClearFocus();
    Super::EndPlay(EndPlayReason);
}

bool UWWNSInteractionComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
    if (!Controller)
    {
        return false;
    }
    Controller->GetPlayerViewPoint(OutLocation, OutRotation);
    return true;
}

bool UWWNSInteractionComponent::TraceFromView(ECollisionChannel Channel, float Range, FHitResult& OutHit,
    const TArray<const AActor*>& IgnoredActors) const
{
    FVector Eye;
    FRotator View;
    if (!GetViewPoint(Eye, View))
    {
        return false;
    }

    FCollisionQueryParams Params(SCENE_QUERY_STAT(WWNSInteractionTrace), false, GetOwner());
    Params.AddIgnoredActors(IgnoredActors);
    return GetWorld()->LineTraceSingleByChannel(OutHit, Eye, Eye + View.Vector() * Range, Channel, Params);
}

UObject* UWWNSInteractionComponent::FindInteractable(AActor* Actor)
{
    if (!Actor)
    {
        return nullptr;
    }
    if (Actor->Implements<UWWNSInteractable>())
    {
        return Actor;
    }
    for (UActorComponent* Component : Actor->GetComponents())
    {
        if (Component && Component->Implements<UWWNSInteractable>())
        {
            return Component;
        }
    }
    return nullptr;
}

void UWWNSInteractionComponent::MakeActorTraceable(AActor* Actor)
{
    if (!Actor)
    {
        return;
    }
    TArray<UPrimitiveComponent*> Primitives;
    Actor->GetComponents(Primitives);
    for (UPrimitiveComponent* Primitive : Primitives)
    {
        if (!Primitive->IsVisible())
        {
            continue;
        }
        if (Primitive->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
        {
            Primitive->SetCollisionResponseToAllChannels(ECR_Ignore);
            Primitive->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        }
        Primitive->SetCollisionResponseToChannel(ECC_WWNSInteractable, ECR_Block);
    }
}

bool UWWNSInteractionComponent::CanTrace() const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    if (!Pawn || !Pawn->IsLocallyControlled())
    {
        return false;
    }

    // Only while exploring: inspection and puzzles own the input then.
    if (const AWWNS_PlayerController* PC = Cast<AWWNS_PlayerController>(Pawn->GetController()))
    {
        return PC->GetControlMode() == EWWNSControlMode::Exploration;
    }
    return true;
}

bool UWWNSInteractionComponent::HasLineOfSight(const FVector& From, const FHitResult& Hit) const
{
    // The Interactable channel passes through walls (they ignore it), so check
    // that nothing visible stands between the eye and the hit point.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(WWNSInteractionSight), false, GetOwner());
    Params.AddIgnoredActor(Hit.GetActor());

    const FVector Direction = (Hit.ImpactPoint - From).GetSafeNormal();
    const FVector To = Hit.ImpactPoint - Direction * 2.0f;
    FHitResult Blocker;
    return !GetWorld()->LineTraceSingleByChannel(Blocker, From, To, ECC_Visibility, Params);
}

void UWWNSInteractionComponent::RefreshFocus()
{
    UpdateFocus();
}

void UWWNSInteractionComponent::UpdateFocus()
{
    if (!CanTrace())
    {
        SetFocus(nullptr, nullptr);
        return;
    }

    // While carrying, the carry component aims at placement targets instead.
    if (UWWNSCarryComponent* Carry = GetOwner()->FindComponentByClass<UWWNSCarryComponent>())
    {
        if (Carry->IsCarrying())
        {
            SetFocus(nullptr, nullptr);
            Carry->UpdatePlacementAim();
            return;
        }
    }

    FVector Eye;
    FRotator View;
    if (!GetViewPoint(Eye, View))
    {
        SetFocus(nullptr, nullptr);
        return;
    }

    FHitResult Hit;
    const bool bHit = TraceFromView(ECC_WWNSInteractable, InteractionRange, Hit);

    AActor* Candidate = bHit ? Hit.GetActor() : nullptr;
    UObject* Interactable = FindInteractable(Candidate);
    const bool bVisible = Interactable && HasLineOfSight(Eye, Hit);
    const bool bUsable = bVisible && IWWNSInteractable::Execute_CanInteract(Interactable, GetOwner());

    if (CVarInteractionDebug.GetValueOnGameThread())
    {
        const FVector End = bHit ? Hit.ImpactPoint : Eye + View.Vector() * InteractionRange;
        const FColor Color = bUsable ? FColor::Green : (Interactable ? FColor::Red : FColor(128, 128, 128));
        DrawDebugLine(GetWorld(), Eye + View.Vector() * 10.0f, End, Color, false, 1.0f / TraceRate + 0.02f, 0, 0.5f);
        if (bHit)
        {
            DrawDebugPoint(GetWorld(), Hit.ImpactPoint, 8.0f, Color, false, 1.0f / TraceRate + 0.02f);
        }
    }

    if (bUsable)
    {
        SetFocus(Candidate, Interactable);
    }
    else
    {
        SetFocus(nullptr, nullptr);
    }
}

void UWWNSInteractionComponent::SetFocus(AActor* NewActor, UObject* NewInteractable)
{
    AActor* OldActor = FocusedActor.Get();
    UObject* OldInteractable = FocusedInteractable.Get();
    if (NewActor == OldActor && NewInteractable == OldInteractable)
    {
        return;
    }

    if (OldInteractable)
    {
        IWWNSInteractable::Execute_OnUnfocused(OldInteractable, GetOwner());
    }
    SetHighlighted(OldActor, false);

    FocusedActor = NewActor;
    FocusedInteractable = NewInteractable;

    if (NewInteractable)
    {
        IWWNSInteractable::Execute_OnFocused(NewInteractable, GetOwner());
    }
    SetHighlighted(NewActor, true);

    UE_LOG(LogWWNSInteraction, Verbose, TEXT("Focus: %s -> %s"),
        *GetNameSafe(OldActor), *GetNameSafe(NewActor));

    OnFocusChanged.Broadcast(NewActor, OldActor);
}

void UWWNSInteractionComponent::ClearFocus()
{
    SetFocus(nullptr, nullptr);
}

void UWWNSInteractionComponent::SetHighlighted(AActor* Actor, bool bHighlighted) const
{
    if (!Actor || !bHighlightFocused)
    {
        return;
    }
    TArray<UPrimitiveComponent*> Primitives;
    Actor->GetComponents(Primitives);
    for (UPrimitiveComponent* Primitive : Primitives)
    {
        if (Primitive->IsVisible())
        {
            Primitive->SetRenderCustomDepth(bHighlighted);
        }
    }
}

FText UWWNSInteractionComponent::GetFocusedPrompt() const
{
    if (UObject* Interactable = FocusedInteractable.Get())
    {
        const FText Prompt = IWWNSInteractable::Execute_GetInteractionPrompt(Interactable);
        return Prompt.IsEmpty() ? NSLOCTEXT("WWNSInteraction", "DefaultPrompt", "Interact") : Prompt;
    }
    return FText::GetEmpty();
}

void UWWNSInteractionComponent::Interact()
{
    if (!CanTrace())
    {
        return;
    }

    if (UWWNSCarryComponent* Carry = GetOwner()->FindComponentByClass<UWWNSCarryComponent>())
    {
        if (Carry->IsCarrying())
        {
            Carry->PlaceOrReturn();
            return;
        }
    }

    // Use what is under the reticle now, not what was there at the last tick.
    UpdateFocus();

    AActor* Target = FocusedActor.Get();
    UObject* Interactable = FocusedInteractable.Get();
    if (!Target || !Interactable || !IWWNSInteractable::Execute_CanInteract(Interactable, GetOwner()))
    {
        return;
    }

    UE_LOG(LogWWNSInteraction, Log, TEXT("Interact: %s (%s)"), *Target->GetName(), *Interactable->GetName());

    // The interaction may change mode (inspection) or move the target (carry);
    // drop the focus first so highlight and prompt do not linger.
    ClearFocus();
    IWWNSInteractable::Execute_Interact(Interactable, GetOwner());
    OnInteracted.Broadcast(Target);
}
