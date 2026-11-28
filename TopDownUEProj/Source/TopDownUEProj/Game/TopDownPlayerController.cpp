#include "Game/TopDownPlayerController.h"

#include "Camera/PlayerCameraManager.h"
#include "Character/PlayerCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputActionValue.h"

ATopDownPlayerController::ATopDownPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
}

void ATopDownPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (DefaultMappingContext)
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}

	// 게임 화면을 클릭하는 첫 번째 클릭이 "마우스 캡처"에만 쓰이고 공격 입력으로 들어가지 않는 문제를 막는다.
	FInputModeGameOnly InputMode;
	InputMode.SetConsumeCaptureMouseDown(false);
	SetInputMode(InputMode);
}

void ATopDownPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		// 프로젝트 설정의 Default Input Component Class가 EnhancedInputComponent가 아니면 여기로 온다.
		UE_LOG(LogTemp, Error, TEXT("TopDownPlayerController: EnhancedInputComponent가 아니어서 입력을 바인딩하지 못했습니다."));
		return;
	}

	if (MoveAction)
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::OnMove);
	}
	// 공격과 대시는 누르는 순간 한 번만 실행한다. 누르고 있는 동안 연사되지 않게 하기 위해서다.
	if (MeleeAttackAction)
	{
		EnhancedInput->BindAction(MeleeAttackAction, ETriggerEvent::Started, this, &ThisClass::OnMeleeAttack);
	}
	if (ShotgunAction)
	{
		EnhancedInput->BindAction(ShotgunAction, ETriggerEvent::Started, this, &ThisClass::OnShotgun);
	}
	if (DashAction)
	{
		EnhancedInput->BindAction(DashAction, ETriggerEvent::Started, this, &ThisClass::OnDash);
	}
}

void ATopDownPlayerController::PlayerTick(float DeltaTime)
{
	// 입력 처리(Super::PlayerTick 안의 ProcessPlayerInput)보다 먼저 조준을 갱신한다.
	// 그래야 클릭한 프레임의 커서 방향으로 공격이 나간다. 순서를 바꾸면 한 프레임 전 방향으로 나간다.
	UpdateAim();

	Super::PlayerTick(DeltaTime);
}

void ATopDownPlayerController::OnMove(const FInputActionValue& Value)
{
	APlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (!PlayerCharacter)
	{
		return;
	}

	// 카메라 기준으로 이동한다. W를 누르면 항상 화면 위쪽으로 움직이게 하기 위해서다.
	// 카메라 Yaw만 쓰므로 카메라가 내려다보는 각도(Pitch)는 이동에 영향을 주지 않는다.
	const FVector2D Input = Value.Get<FVector2D>();
	const float CameraYaw = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation().Yaw : 0.f;
	const FRotator YawRotation(0.f, CameraYaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	PlayerCharacter->Move(Forward, Input.Y);
	PlayerCharacter->Move(Right, Input.X);
}

void ATopDownPlayerController::OnMeleeAttack()
{
	if (APlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->MeleeAttack();
	}
}

void ATopDownPlayerController::OnShotgun()
{
	if (APlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->FireShotgun();
	}
}

void ATopDownPlayerController::OnDash()
{
	if (APlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->Dash();
	}
}

void ATopDownPlayerController::UpdateAim()
{
	APlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (!PlayerCharacter)
	{
		return;
	}

	FVector RayOrigin;
	FVector RayDirection;
	if (!DeprojectMousePositionToWorld(RayOrigin, RayDirection) || FMath::IsNearlyZero(RayDirection.Z))
	{
		return;
	}

	// 커서 광선을 캐릭터 높이의 수평면과 교차시켜 조준점을 구한다.
	// GetHitResultUnderCursor를 쓰지 않는 이유: 커서가 적이나 벽 위에 있으면 맞은 지점의 높이가
	// 달라져서 조준 방향이 흔들린다. 수평면 교차는 충돌 설정과 상관없이 항상 같은 결과를 준다.
	const float PlaneZ = PlayerCharacter->GetActorLocation().Z;
	const float T = (PlaneZ - RayOrigin.Z) / RayDirection.Z;
	if (T <= 0.f)
	{
		return;
	}

	PlayerCharacter->AimAt(RayOrigin + RayDirection * T);
}

APlayerCharacter* ATopDownPlayerController::GetPlayerCharacter() const
{
	return Cast<APlayerCharacter>(GetPawn());
}
