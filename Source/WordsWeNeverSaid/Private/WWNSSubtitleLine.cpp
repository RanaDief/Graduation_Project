#include "WWNSSubtitleLine.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "WWNSGameUserSettings.h"

namespace
{
    // Indexed by UWWNSGameUserSettings::SubtitleSize and SubtitleBackground.
    constexpr int32 FontSizes[] = { 18, 22, 28, 34 };
    constexpr float BackingOpacity[] = { 0.0f, 0.5f, 0.9f };
}

void SWWNSSubtitleLine::Construct(const FArguments&)
{
    SetVisibility(EVisibility::Collapsed);

    ChildSlot
    .HAlign(HAlign_Center)
    .VAlign(VAlign_Bottom)
    .Padding(FMargin(80.0f, 0.0f, 80.0f, 72.0f))
    [
        SNew(SBox)
        .MaxDesiredWidth(1100.0f)
        [
            SAssignNew(Backing, SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .Padding(FMargin(16.0f, 8.0f))
            [
                SAssignNew(Line, STextBlock)
                .Justification(ETextJustify::Center)
                .AutoWrapText(true)
                .ColorAndOpacity(FLinearColor::White)
                .ShadowOffset(FVector2D(1.0, 1.0))
                .ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
            ]
        ]
    ];
}

void SWWNSSubtitleLine::SetLine(const FText& Text)
{
    const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
    if (Text.IsEmpty() || (Settings && !Settings->bSubtitles))
    {
        SetVisibility(EVisibility::Collapsed);
        return;
    }

    const int32 Size = Settings ? FMath::Clamp(Settings->SubtitleSize, 0, 3) : 1;
    const int32 Background = Settings ? FMath::Clamp(Settings->SubtitleBackground, 0, 2) : 1;

    Line->SetText(Text);
    Line->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FontSizes[Size]));
    Backing->SetBorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, BackingOpacity[Background]));
    SetVisibility(EVisibility::HitTestInvisible);
}
