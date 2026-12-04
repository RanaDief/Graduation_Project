#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WWNSMenuPlayerController.generated.h"

class UUserWidget;

/**
 * Player controller for menu maps such as L_MainMenu: shows MenuWidgetClass
 * with the mouse cursor and UI-only input. No pawn is needed.
 */
UCLASS()
class WORDSWENEVERSAID_API AWWNSMenuPlayerController : public APlayerController
{
    GENERATED_BODY()

public:

    /** Widget shown when the map starts, e.g. WBP_MainMenu. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Menu")
    TSubclassOf<UUserWidget> MenuWidgetClass;

    UFUNCTION(BlueprintPure, Category = "Menu")
    UUserWidget* GetMenuWidget() const { return MenuWidget; }

protected:

    virtual void BeginPlay() override;

private:

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> MenuWidget;
};
