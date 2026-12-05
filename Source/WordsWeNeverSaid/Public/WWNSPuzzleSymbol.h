#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WWNSInteractable.h"
#include "WWNSPuzzleSymbol.generated.h"

class AWWNSPuzzleSymbol;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class EWWNSSymbolState : uint8
{
    Hidden,
    Idle,
    Active,
    Rejected,
    Connected
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
    FOnWWNSSymbolStateChanged,
    AWWNSPuzzleSymbol*, Symbol,
    EWWNSSymbolState, NewState,
    EWWNSSymbolState, OldState);

DECLARE_MULTICAST_DELEGATE_OneParam(FOnWWNSSymbolPressed, AWWNSPuzzleSymbol*);

UCLASS(Blueprintable)
class WORDSWENEVERSAID_API AWWNSPuzzleSymbol : public AActor, public IWWNSInteractable
{
    GENERATED_BODY()

public:

    AWWNSPuzzleSymbol();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol")
    FName StepID;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol")
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol")
    FText Prompt;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look")
    FLinearColor PlateColor = FLinearColor(0.02f, 0.02f, 0.025f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look")
    FColor IdleColor = FColor(110, 120, 135);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look")
    FColor ActiveColor = FColor(255, 200, 110);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look")
    FColor RejectedColor = FColor(255, 45, 35);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look")
    FColor ConnectedColor = FColor(255, 245, 215);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float PlateTint = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look", meta = (ClampMin = "0.0"))
    float GlowIntensity = 40.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Symbol|Look", meta = (ClampMin = "0.0"))
    float FlickerInterval = 0.08f;

    UPROPERTY(BlueprintAssignable, Category = "Symbol")
    FOnWWNSSymbolStateChanged OnStateChanged;

    FOnWWNSSymbolPressed OnPressed;

    UFUNCTION(BlueprintCallable, Category = "Symbol")
    void SetState(EWWNSSymbolState NewState);

    UFUNCTION(BlueprintPure, Category = "Symbol")
    EWWNSSymbolState GetState() const { return State; }

    UFUNCTION(BlueprintCallable, Category = "Symbol")
    void SetInputLocked(bool bLocked) { bInputLocked = bLocked; }

    UFUNCTION(BlueprintPure, Category = "Symbol")
    bool IsInputLocked() const { return bInputLocked; }

    UFUNCTION(BlueprintPure, Category = "Symbol")
    bool IsFlickering() const;

    virtual bool CanInteract_Implementation(AActor* InteractingActor) const override;
    virtual void Interact_Implementation(AActor* InteractingActor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;

    virtual void OnConstruction(const FTransform& Transform) override;

protected:

    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Symbol")
    TObjectPtr<UStaticMeshComponent> Plate;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Symbol")
    TObjectPtr<UTextRenderComponent> Glyph;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Symbol")
    TObjectPtr<UPointLightComponent> Glow;

private:

    void RefreshLook();
    void ApplyState();
    void ShowColor(const FColor& Color, bool bGlow);

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PlateMaterial;

    void ToggleFlicker();
    FColor GetStateColor() const;

    EWWNSSymbolState State = EWWNSSymbolState::Idle;
    bool bInputLocked = false;
    bool bFlickerOn = true;
    FTimerHandle FlickerTimer;
};
