#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SBorder;
class STextBlock;

/**
 * One subtitle line, centred near the bottom of the screen. Follows the
 * player's Subtitles, Subtitle Size and Subtitle Background settings
 * (UWWNSGameUserSettings) each time a line is shown. Interface Scale applies
 * through the engine's application scale, like the rest of the UI.
 */
class SWWNSSubtitleLine : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SWWNSSubtitleLine) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    /** Shows Text, or hides the line when Text is empty or subtitles are off. */
    void SetLine(const FText& Text);

private:
    TSharedPtr<SBorder> Backing;
    TSharedPtr<STextBlock> Line;
};
