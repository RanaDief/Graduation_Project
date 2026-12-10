#include "WWNS_HUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/Pawn.h"
#include "WWNSCarryComponent.h"
#include "WWNSGameUserSettings.h"
#include "WWNSInspectableComponent.h"
#include "WWNSInspectionComponent.h"
#include "WWNSInteractionComponent.h"

#define LOCTEXT_NAMESPACE "WWNSHUD"

void AWWNS_HUD::DrawHUD()
{
    Super::DrawHUD();

    const APawn* Pawn = GetOwningPawn();
    if (!bShowInteractionHUD || !Pawn || !Canvas)
    {
        return;
    }

    const FVector2D Centre(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
    const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
    bDrawReticleSetting = !Settings || Settings->bShowReticle;
    bDrawPromptSetting = !Settings || Settings->bShowInteractionPrompts;
    bDrawHintSetting = !Settings || Settings->bShowInspectionHints;
    if (Settings)
    {
        InteractKeyLabel = UWWNSGameUserSettings::GetBoundKey(GetOwningPlayerController()->GetLocalPlayer(), TEXT("Interact"), EKeys::E).GetDisplayName(false);
    }

    const UWWNSInspectionComponent* Inspection = Pawn->FindComponentByClass<UWWNSInspectionComponent>();
    if (Inspection && Inspection->GetInspected())
    {
        DrawInspection(*Inspection->GetInspected());
        return;
    }

    const UWWNSCarryComponent* Carry = Pawn->FindComponentByClass<UWWNSCarryComponent>();
    if (Carry && Carry->IsCarrying())
    {
        const bool bRejected = Carry->GetSecondsSinceRejection() < 1.5f;
        DrawReticle(Centre, Carry->GetAimedTarget() != nullptr);
        DrawPrompt(Centre, Carry->GetPrompt(),
            bRejected ? FLinearColor(1.0f, 0.55f, 0.45f, 0.95f) : ActiveColor);
        return;
    }

    const UWWNSInteractionComponent* Interaction = Pawn->FindComponentByClass<UWWNSInteractionComponent>();
    const bool bFocused = Interaction && Interaction->GetFocusedActor();
    DrawReticle(Centre, bFocused);
    if (bFocused)
    {
        DrawPrompt(Centre, Interaction->GetFocusedPrompt(), ActiveColor);
    }
}

void AWWNS_HUD::DrawReticle(const FVector2D& Centre, bool bActive)
{
    if (!bDrawReticleSetting)
    {
        return;
    }
    // A dot at rest; a slightly larger, brighter square when something is in reach.
    const float Size = bActive ? 7.0f : 3.0f;
    const FLinearColor Color = bActive ? ActiveColor : ReticleColor;
    DrawRect(Color, Centre.X - Size * 0.5f, Centre.Y - Size * 0.5f, Size, Size);
}

void AWWNS_HUD::DrawPrompt(const FVector2D& Centre, const FText& Text, const FLinearColor& Color)
{
    if (!bDrawPromptSetting)
    {
        return;
    }
    if (Text.IsEmpty())
    {
        return;
    }
    const FString Line = FString::Printf(TEXT("%s   %s"), *InteractKeyLabel.ToString(), *Text.ToString());
    DrawTextCentred(Line, Centre.X, Centre.Y + 28.0f, Color, 1.0f);
}

void AWWNS_HUD::DrawInspection(const UWWNSInspectableComponent& Inspectable)
{
    const float X = Canvas->ClipX * 0.5f;
    float Y = Canvas->ClipY * 0.80f;

    if (!Inspectable.DisplayName.IsEmpty())
    {
        DrawTextCentred(Inspectable.DisplayName.ToString(), X, Y, ActiveColor, 1.3f);
        Y += 30.0f;
    }

    if (!Inspectable.Description.IsEmpty())
    {
        TArray<FString> Lines;
        Inspectable.Description.ToString().ParseIntoArrayLines(Lines);
        for (const FString& Line : Lines)
        {
            DrawTextCentred(Line, X, Y, FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 1.0f);
            Y += 22.0f;
        }
    }

    if (!bDrawHintSetting)
    {
        return;
    }
    const FText Controls = LOCTEXT("InspectControls", "Mouse  turn     Wheel  zoom     E / Right mouse  put back");
    DrawTextCentred(Controls.ToString(), X, Canvas->ClipY - 40.0f, ReticleColor, 0.9f);
}

void AWWNS_HUD::DrawTextCentred(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
{
    UFont* Font = GEngine->GetMediumFont();
    float Width = 0.0f;
    float Height = 0.0f;
    GetTextSize(Text, Width, Height, Font, Scale);

    // Soft shadow so the text reads on light walls.
    FCanvasTextItem Shadow(FVector2D(X - Width * 0.5f + 1.0f, Y + 1.0f), FText::FromString(Text), Font,
        FLinearColor(0.0f, 0.0f, 0.0f, Color.A * 0.6f));
    Shadow.Scale = FVector2D(Scale, Scale);
    Canvas->DrawItem(Shadow);

    FCanvasTextItem Item(FVector2D(X - Width * 0.5f, Y), FText::FromString(Text), Font, Color);
    Item.Scale = FVector2D(Scale, Scale);
    Canvas->DrawItem(Item);
}

#undef LOCTEXT_NAMESPACE
