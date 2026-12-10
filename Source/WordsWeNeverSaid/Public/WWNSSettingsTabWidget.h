#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "WWNSSettingsTabWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UTexture2D;
class UWWNSSettingsMenuWidget;

/**
 * A category button in the settings menu's tab column: an icon over a
 * label. Layout lives in WBP_SettingsTab (TabButton, IconImage, LabelText).
 */
UCLASS(Abstract)
class WORDSWENEVERSAID_API UWWNSSettingsTabWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settings Tab|Style")
    FSlateColor Color = FSlateColor(FLinearColor(0.47f, 0.39f, 0.30f));

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settings Tab|Style")
    FSlateColor SelectedColor = FSlateColor(FLinearColor(0.86f, 0.70f, 0.50f));

    void Setup(UWWNSSettingsMenuWidget* InMenu, int32 InIndex, const FText& Label, UTexture2D* Icon);
    void SetSelected(bool bSelected);

    /** False when the bound widgets are missing (the editor's thumbnail renderer builds incomplete trees). */
    bool IsComplete() const { return TabButton && IconImage && LabelText; }

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Settings Tab", meta = (BindWidget))
    TObjectPtr<UButton> TabButton;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Tab", meta = (BindWidget))
    TObjectPtr<UImage> IconImage;

    UPROPERTY(BlueprintReadOnly, Category = "Settings Tab", meta = (BindWidget))
    TObjectPtr<UTextBlock> LabelText;

    virtual void NativeOnInitialized() override;

private:

    UFUNCTION()
    void HandleClicked();

    UPROPERTY(Transient)
    TObjectPtr<UWWNSSettingsMenuWidget> Menu;

    int32 Index = INDEX_NONE;
    FButtonStyle BaseStyle;
};
