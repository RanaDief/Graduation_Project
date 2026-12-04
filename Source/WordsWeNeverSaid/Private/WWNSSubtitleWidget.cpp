#include "WWNSSubtitleWidget.h"

#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "WWNSGameUserSettings.h"

namespace
{
    void SetFontSize(UTextBlock* Text, int32 Size)
    {
        // Keep the font and style chosen in the designer; change only the size.
        FSlateFontInfo Font = Text->GetFont();
        Font.Size = Size;
        Text->SetFont(Font);
    }
}

void UWWNSSubtitleWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetVisibility(ESlateVisibility::Collapsed); // until there is a line
}

bool UWWNSSubtitleWidget::AreSubtitlesEnabled()
{
    const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
    return !Settings || Settings->bSubtitles;
}

int32 UWWNSSubtitleWidget::GetFontSize() const
{
    const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
    const int32 Choice = Settings ? Settings->SubtitleSize : 1;
    return FontSizes.IsValidIndex(Choice) ? FontSizes[Choice] : 22;
}

float UWWNSSubtitleWidget::GetBackgroundOpacity() const
{
    const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get();
    const int32 Choice = Settings ? Settings->SubtitleBackground : 1;
    return BackgroundOpacity.IsValidIndex(Choice) ? BackgroundOpacity[Choice] : 0.5f;
}

void UWWNSSubtitleWidget::ShowSubtitle_Implementation(const FWWNSSubtitle& Subtitle)
{
    if (!AreSubtitlesEnabled())
    {
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    const int32 Size = GetFontSize();
    if (SubtitleText)
    {
        SubtitleText->SetText(Subtitle.Text);
        SetFontSize(SubtitleText, Size);
    }
    if (SpeakerText)
    {
        SpeakerText->SetText(Subtitle.Speaker);
        SetFontSize(SpeakerText, Size);
        SpeakerText->SetVisibility(Subtitle.Speaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
    if (Backing)
    {
        FLinearColor Color = Backing->GetBrushColor();
        Color.A = GetBackgroundOpacity();
        Backing->SetBrushColor(Color);
    }
    // Never takes clicks or focus from the game or menus.
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UWWNSSubtitleWidget::HideSubtitle_Implementation()
{
    SetVisibility(ESlateVisibility::Collapsed);
}
