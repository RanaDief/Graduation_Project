#include "WWNSSettingsTabWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "WWNSSettingsMenuWidget.h"

void UWWNSSettingsTabWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    TabButton->OnClicked.AddDynamic(this, &UWWNSSettingsTabWidget::HandleClicked);
}

void UWWNSSettingsTabWidget::Setup(UWWNSSettingsMenuWidget* InMenu, int32 InIndex, const FText& Label, UTexture2D* Icon)
{
    Menu = InMenu;
    Index = InIndex;
    BaseStyle = TabButton->GetStyle(); // the designer's style, before SetSelected changes it
    LabelText->SetText(Label);
    if (Icon)
    {
        IconImage->SetBrushFromTexture(Icon);
    }
    SetSelected(false);
}

void UWWNSSettingsTabWidget::SetSelected(bool bSelected)
{
    const FSlateColor& C = bSelected ? SelectedColor : Color;
    LabelText->SetColorAndOpacity(C);
    IconImage->SetColorAndOpacity(C.GetSpecifiedColor());

    // The button's Hovered brush is the selected look; use it as Normal when selected.
    FButtonStyle Style = BaseStyle;
    if (bSelected)
    {
        Style.SetNormal(BaseStyle.Hovered);
    }
    TabButton->SetStyle(Style);
}

void UWWNSSettingsTabWidget::HandleClicked()
{
    if (Menu)
    {
        Menu->SelectTab(Index);
    }
}
