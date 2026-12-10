#include "WWNS_PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputActionValue.h"
#include "WWNSCarryComponent.h"
#include "WWNSGameUserSettings.h"
#include "WWNSInspectionComponent.h"
#include "WWNSInteractionComponent.h"
#include "WWNSLog.h"

AWWNS_PlayerCharacter::AWWNS_PlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = false;

    // Deliberate walking pace; no sprint (Core-Gameplay, Locomotion).
    GetCharacterMovement()->MaxWalkSpeed = 275.0f;

    // First person: the body turns with the view horizontally; the camera
    // alone tilts up and down.
    bUseControllerRotationYaw = true;
    bUseControllerRotationPitch = false;
    bUseControllerRotationRoll = false;

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, BaseEyeHeight));
    FirstPersonCamera->bUsePawnControlRotation = true;

    // Held and inspected objects use first-person rendering: drawn scaled
    // toward the eye so they do not clip into a nearby wall, while looking the
    // same size on screen. Lower values protect against closer walls but push
    // objects toward the near clip plane; UWWNSInspectionComponent::
    // GetMinHoldDistance keeps them clear of it.
    FirstPersonCamera->SetEnableFirstPersonScale(true);
    FirstPersonCamera->SetFirstPersonScale(0.5f);

    Interaction = CreateDefaultSubobject<UWWNSInteractionComponent>(TEXT("Interaction"));
    Inspection = CreateDefaultSubobject<UWWNSInspectionComponent>(TEXT("Inspection"));
    Carry = CreateDefaultSubobject<UWWNSCarryComponent>(TEXT("Carry"));

    // Floating camera with no visible body by default (architecture doc §7).
    // The body mesh never takes part in collision or interaction traces.
    GetMesh()->SetVisibility(false);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AWWNS_PlayerCharacter::BeginPlay()
{
    Super::BeginPlay();

    ApplyUserSettings();
    UWWNSGameUserSettings::OnSettingsApplied.AddUObject(this, &AWWNS_PlayerCharacter::ApplyUserSettings);

    USkeletalMeshComponent* Body = GetMesh();
    Body->SetVisibility(bShowBodyInFirstPerson);

    if (bShowBodyInFirstPerson && !HeadBoneName.IsNone())
    {
        if (Body->GetBoneIndex(HeadBoneName) == INDEX_NONE)
        {
            UE_LOG(LogWWNSPlayer, Warning,
                TEXT("%s: bone '%s' not found on the body mesh; the head may block the camera."),
                *GetName(), *HeadBoneName.ToString());
        }
        else
        {
            Body->HideBoneByName(HeadBoneName, EPhysBodyOp::PBO_None);
        }
    }
}

void AWWNS_PlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!Input)
    {
        UE_LOG(LogWWNSPlayer, Error,
            TEXT("%s needs an EnhancedInputComponent; check DefaultInputComponentClass in DefaultInput.ini."),
            *GetName());
        return;
    }

    if (MoveAction)
    {
        Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AWWNS_PlayerCharacter::Move);
    }
    if (LookAction)
    {
        Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AWWNS_PlayerCharacter::Look);
    }
    if (JumpAction)
    {
        Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
        Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
    }
    if (InteractAction)
    {
        Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AWWNS_PlayerCharacter::Interact);
    }
    if (InspectRotateAction)
    {
        Input->BindAction(InspectRotateAction, ETriggerEvent::Triggered, this, &AWWNS_PlayerCharacter::InspectRotate);
    }
    if (InspectZoomAction)
    {
        Input->BindAction(InspectZoomAction, ETriggerEvent::Triggered, this, &AWWNS_PlayerCharacter::InspectZoom);
    }
    if (InspectExitAction)
    {
        Input->BindAction(InspectExitAction, ETriggerEvent::Started, this, &AWWNS_PlayerCharacter::InspectExit);
    }

    if (!MoveAction || !LookAction)
    {
        UE_LOG(LogWWNSPlayer, Warning,
            TEXT("%s is missing MoveAction or LookAction; assign them on the Blueprint."),
            *GetName());
    }
}

void AWWNS_PlayerCharacter::Move(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();

    // The actor's yaw follows the view, so its axes are the walking axes.
    AddMovementInput(GetActorForwardVector(), Axis.Y);
    AddMovementInput(GetActorRightVector(), Axis.X);
}

void AWWNS_PlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UWWNSGameUserSettings::OnSettingsApplied.RemoveAll(this);
    Super::EndPlay(EndPlayReason);
}

void AWWNS_PlayerCharacter::ApplyUserSettings()
{
    if (const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get())
    {
        FirstPersonCamera->SetFieldOfView(Settings->FieldOfView);
    }
}

void AWWNS_PlayerCharacter::Look(const FInputActionValue& Value)
{
    FVector2D Axis = Value.Get<FVector2D>();
    if (const UWWNSGameUserSettings* Settings = UWWNSGameUserSettings::Get())
    {
        Axis *= Settings->MouseSensitivity;
        Axis.X *= Settings->bInvertLookX ? -1.0f : 1.0f;
        Axis.Y *= Settings->bInvertLookY ? -1.0f : 1.0f;
    }

    AddControllerYawInput(Axis.X);
    AddControllerPitchInput(Axis.Y);
}

void AWWNS_PlayerCharacter::Interact()
{
    Interaction->Interact();
}

void AWWNS_PlayerCharacter::InspectRotate(const FInputActionValue& Value)
{
    Inspection->Rotate(Value.Get<FVector2D>());
}

void AWWNS_PlayerCharacter::InspectZoom(const FInputActionValue& Value)
{
    Inspection->Zoom(Value.Get<float>());
}

void AWWNS_PlayerCharacter::InspectExit()
{
    Inspection->EndInspection();
}
