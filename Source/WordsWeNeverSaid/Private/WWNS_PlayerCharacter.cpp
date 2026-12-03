#include "WWNS_PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "WWNSLog.h"

AWWNS_PlayerCharacter::AWWNS_PlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = false;

    // First person: the body turns with the view horizontally; the camera
    // alone tilts up and down.
    bUseControllerRotationYaw = true;
    bUseControllerRotationPitch = false;
    bUseControllerRotationRoll = false;

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, BaseEyeHeight));
    FirstPersonCamera->bUsePawnControlRotation = true;

    // Floating camera with no visible body by default (architecture doc §7).
    // The body mesh never takes part in collision or interaction traces.
    GetMesh()->SetVisibility(false);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AWWNS_PlayerCharacter::BeginPlay()
{
    Super::BeginPlay();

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

void AWWNS_PlayerCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();

    AddControllerYawInput(Axis.X);
    AddControllerPitchInput(Axis.Y);
}

void AWWNS_PlayerCharacter::Interact()
{
    OnInteractPressed();
}
