#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WWNSSubtitleSubsystem.h"
#include "WWNSSubtitleWidget.generated.h"

class UBorder;
class UTextBlock;

/**
 * Base class for the subtitle widget (WBP_Subtitles). UWWNSSubtitleSubsystem
 * creates it and calls ShowSubtitle / HideSubtitle.
 *
 * Works with no Blueprint code: name a Text Block "SubtitleText" and it gets
 * the line. Optional: a Text Block "SpeakerText" for the speaker's name and a
 * Border "Backing" behind the text. The player's Subtitles, Subtitle Size and
 * Subtitle Background settings are applied to those.
 *
 * To animate, override Show Subtitle / Hide Subtitle in the Widget Blueprint
 * and call the parent first (or do everything yourself).
 *
 * Docs/UI/Subtitles.md
 */
UCLASS(Abstract)
class WORDSWENEVERSAID_API UWWNSSubtitleWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    /** A line should be on screen. Default: fills the named widgets and shows them. */
    UFUNCTION(BlueprintNativeEvent, Category = "Subtitles")
    void ShowSubtitle(const FWWNSSubtitle& Subtitle);

    /** The screen should be clear. Default: hides the widget. */
    UFUNCTION(BlueprintNativeEvent, Category = "Subtitles")
    void HideSubtitle();

    /** The player's Subtitles setting. */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    static bool AreSubtitlesEnabled();

    /** Font size for the player's Subtitle Size setting, from FontSizes. */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    int32 GetFontSize() const;

    /** Backing opacity for the player's Subtitle Background setting, from BackgroundOpacity. */
    UFUNCTION(BlueprintPure, Category = "Subtitles")
    float GetBackgroundOpacity() const;

protected:

    virtual void NativeConstruct() override;

    /** Font size for each Subtitle Size choice: Small, Medium, Large, Extra Large. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subtitles")
    TArray<int32> FontSizes = { 18, 22, 28, 34 };

    /** Backing opacity for each Subtitle Background choice: None, Dim, Solid. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subtitles")
    TArray<float> BackgroundOpacity = { 0.0f, 0.5f, 0.9f };

    UPROPERTY(BlueprintReadOnly, Category = "Subtitles", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SubtitleText;

    UPROPERTY(BlueprintReadOnly, Category = "Subtitles", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SpeakerText;

    UPROPERTY(BlueprintReadOnly, Category = "Subtitles", meta = (BindWidgetOptional))
    TObjectPtr<UBorder> Backing;
};
