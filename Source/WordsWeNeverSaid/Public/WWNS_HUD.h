#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WWNS_HUD.generated.h"

/**
 * Minimal player-facing feedback for the interaction system
 * (Core-Gameplay "Interaction Feedback", GDD §5.2):
 *
 *  - a small centre reticle that grows when an object is in reach,
 *  - the action next to it ("E  Inspect", "E  Place"),
 *  - while inspecting, the object's name, description and the controls.
 *
 * Drawn with the canvas so it needs no assets. A UMG version can replace it
 * later by reading the same component state.
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNS_HUD : public AHUD
{
    GENERATED_BODY()

public:

    /** Hide everything, e.g. during memory presentations. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
    bool bShowInteractionHUD = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
    FLinearColor ReticleColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.55f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
    FLinearColor ActiveColor = FLinearColor(1.0f, 0.95f, 0.85f, 0.95f);

    /** Key named in prompts. Display only; the binding lives in IMC_Default. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
    FText InteractKeyLabel = NSLOCTEXT("WWNSHUD", "InteractKey", "E");

    virtual void DrawHUD() override;

private:

    void DrawReticle(const FVector2D& Centre, bool bActive);
    void DrawPrompt(const FVector2D& Centre, const FText& Text, const FLinearColor& Color);
    void DrawInspection(const class UWWNSInspectableComponent& Inspectable);
    void DrawTextCentred(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale);

    /** Player settings, read each frame (Settings > General). */
    bool bDrawReticleSetting = true;
    bool bDrawPromptSetting = true;
    bool bDrawHintSetting = true;
};
