#include "WWNSMainMenuWidget.h"

#include "Components/Button.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WWNSLog.h"

void UWWNSMainMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    NewGameButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleNewGameClicked);
    ContinueButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleContinueClicked);
    OptionsButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleOptionsClicked);
    QuitButton->OnClicked.AddDynamic(this, &UWWNSMainMenuWidget::HandleQuitClicked);
}

void UWWNSMainMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    bLeaving = false;
    ContinueButton->SetIsEnabled(CanContinue());

    FadeElapsed = 0.0f;
    SetRenderOpacity(FadeInTime > 0.0f ? 0.0f : 1.0f);

    FocusFirstButton();
}

void UWWNSMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (FadeInTime > 0.0f && FadeElapsed < FadeInTime)
    {
        FadeElapsed = FMath::Min(FadeElapsed + InDeltaTime, FadeInTime);
        SetRenderOpacity(FMath::SmoothStep(0.0f, 1.0f, FadeElapsed / FadeInTime));
    }
}

bool UWWNSMainMenuWidget::CanContinue_Implementation() const
{
    return false;
}

void UWWNSMainMenuWidget::FocusFirstButton()
{
    for (UButton* Button : { NewGameButton.Get(), ContinueButton.Get(), OptionsButton.Get(), QuitButton.Get() })
    {
        if (Button && Button->GetIsEnabled())
        {
            Button->SetKeyboardFocus();
            return;
        }
    }
}

void UWWNSMainMenuWidget::StartNewGame()
{
    if (bLeaving)
    {
        return;
    }
    if (NewGameLevel.IsNull())
    {
        UE_LOG(LogWWNSProgression, Warning, TEXT("%s: New Game Level is not set"), *GetName());
        return;
    }

    bLeaving = true;
    UE_LOG(LogWWNSProgression, Log, TEXT("New game: opening %s"), *NewGameLevel.ToString());

    // The gameplay controller sets its own input mode on BeginPlay; this
    // just stops the menu holding the cursor during the load.
    if (APlayerController* PC = GetOwningPlayer())
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->SetShowMouseCursor(false);
    }

    UGameplayStatics::OpenLevelBySoftObjectPtr(this, NewGameLevel);
}

void UWWNSMainMenuWidget::QuitGame()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UWWNSMainMenuWidget::HandleNewGameClicked()
{
    StartNewGame();
}

void UWWNSMainMenuWidget::HandleContinueClicked()
{
    OnContinueRequested();
}

void UWWNSMainMenuWidget::HandleOptionsClicked()
{
    UE_LOG(LogWWNSProgression, Log, TEXT("Options requested"));
    OnOptionsRequested();
}

void UWWNSMainMenuWidget::HandleQuitClicked()
{
    QuitGame();
}
