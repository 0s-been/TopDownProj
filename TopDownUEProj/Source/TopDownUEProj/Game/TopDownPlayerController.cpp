#include "Game/TopDownPlayerController.h"

#include "Camera/PlayerCameraManager.h"
#include "Character/PlayerCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Game/TopDownGameMode.h"
#include "Game/TopDownGameState.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TopDownUEProj.h"
#include "UI/TopDownHUD.h"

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

	ApplyGameInputMode();

	// 게임 오버가 되면 화면을 바꾼다. 싱글 플레이라 GameState는 이 시점에 이미 있다.
	if (ATopDownGameState* State = GetWorld()->GetGameState<ATopDownGameState>())
	{
		State->OnGameOver.AddUniqueDynamic(this, &ThisClass::HandleGameOver);
	}
}

void ATopDownPlayerController::ApplyGameInputMode()
{
	// 게임 화면을 클릭하는 첫 번째 클릭이 "마우스 캡처"에만 쓰이고 공격 입력으로 들어가지 않는 문제를 막는다.
	FInputModeGameOnly InputMode;
	InputMode.SetConsumeCaptureMouseDown(false);
	SetInputMode(InputMode);
}

void ATopDownPlayerController::OnPause()
{
	SetGamePaused(!IsPaused());
}

void ATopDownPlayerController::SetGamePaused(bool bPause)
{
	// 게임 오버 화면에서는 일시정지를 쓰지 않는다 (이미 게임이 끝났고 버튼도 게임 오버 화면에 있다).
	if (bGameOver && bPause)
	{
		return;
	}

	SetPause(bPause);
	if (ATopDownHUD* HUD = GetTopDownHUD())
	{
		HUD->ShowPauseMenu(bPause);
	}

	if (bPause)
	{
		// 마우스로 메뉴 버튼을 누를 수 있게 하고, 키보드(일시정지 키)는 계속 게임 입력으로 받는다.
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
	}
	else
	{
		ApplyGameInputMode();
	}
}

void ATopDownPlayerController::HandleGameOver()
{
	bGameOver = true;
	// 일시정지 중에 게임 오버가 될 수는 없지만, 혹시 켜져 있으면 푼다.
	if (IsPaused())
	{
		SetPause(false);
	}

	const ATopDownGameState* State = GetWorld()->GetGameState<ATopDownGameState>();
	if (ATopDownHUD* HUD = GetTopDownHUD())
	{
		HUD->ShowGameOver(State ? State->GetKillCount() : 0);
	}

	// 게임 오버 화면의 버튼만 누를 수 있게 한다.
	FInputModeUIOnly InputMode;
	SetInputMode(InputMode);
}

void ATopDownPlayerController::ReturnToMainMenu()
{
	SetPause(false);
	UGameplayStatics::OpenLevel(this, MainMenuLevelName);
}

void ATopDownPlayerController::RestartGameLevel()
{
	SetPause(false);
	// 재시작 규칙은 GameMode에 있다 (현재 레벨 다시 열기).
	if (ATopDownGameMode* GameMode = GetWorld()->GetAuthGameMode<ATopDownGameMode>())
	{
		GameMode->RestartGame();
	}
}

void ATopDownPlayerController::QuitToDesktop()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

ATopDownHUD* ATopDownPlayerController::GetTopDownHUD() const
{
	return Cast<ATopDownHUD>(GetHUD());
}

void ATopDownPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		// 프로젝트 설정의 Default Input Component Class가 EnhancedInputComponent가 아니면 여기로 온다.
		UE_LOG(LogTopDown, Error, TEXT("TopDownPlayerController: EnhancedInputComponent가 아니어서 입력을 바인딩하지 못했습니다."));
		return;
	}

	if (MoveAction)
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::OnMove);
	}
	// 산탄과 대시는 누르는 순간 한 번만 실행한다. 누르고 있는 동안 연사되지 않게 하기 위해서다.
	// 좌클릭은 누름과 뗌을 따로 받는다: 누르고 있던 시간으로 콤보 공격과 차징 공격을 가른다.
	// 뗌은 Completed와 Canceled 둘 다 받는다. 어느 쪽으로 끝나도 차징 상태가 남지 않게 하기 위해서다.
	if (MeleeAttackAction)
	{
		EnhancedInput->BindAction(MeleeAttackAction, ETriggerEvent::Started, this, &ThisClass::OnMeleePressed);
		EnhancedInput->BindAction(MeleeAttackAction, ETriggerEvent::Completed, this, &ThisClass::OnMeleeReleased);
		EnhancedInput->BindAction(MeleeAttackAction, ETriggerEvent::Canceled, this, &ThisClass::OnMeleeReleased);
	}
	if (ShotgunAction)
	{
		EnhancedInput->BindAction(ShotgunAction, ETriggerEvent::Started, this, &ThisClass::OnShotgun);
	}
	if (DashAction)
	{
		EnhancedInput->BindAction(DashAction, ETriggerEvent::Started, this, &ThisClass::OnDash);
	}
	if (UltimateAction)
	{
		EnhancedInput->BindAction(UltimateAction, ETriggerEvent::Started, this, &ThisClass::OnUltimate);
	}
	if (PauseAction)
	{
		// 일시정지 중에도 동작해야 풀 수 있다. Enhanced Input에서는 바인딩이 아니라 IA 에셋의 bTriggerWhenPaused로 정한다.
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &ThisClass::OnPause);
	}
}

void ATopDownPlayerController::PlayerTick(float DeltaTime)
{
	// 입력 처리(Super::PlayerTick 안의 ProcessPlayerInput)보다 먼저 조준을 갱신한다.
	// 그래야 클릭한 프레임의 커서 방향으로 공격이 나간다. 순서를 바꾸면 한 프레임 전 방향으로 나간다.
	// 일시정지나 게임 오버 중에는 메뉴를 누르는 마우스를 따라 캐릭터가 돌지 않게 한다.
	if (!IsPaused() && !bGameOver)
	{
		UpdateAim();
	}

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

void ATopDownPlayerController::OnMeleePressed()
{
	if (APlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->MeleePressed();
	}
}

void ATopDownPlayerController::OnMeleeReleased()
{
	if (APlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->MeleeReleased();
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

	// 캐릭터는 이동 방향을 보므로 커서 쪽으로 돌리지 않고, 지점만 알려 준다(필살기 방향).
	PlayerCharacter->SetCursorTarget(RayOrigin + RayDirection * T);
}

void ATopDownPlayerController::OnUltimate()
{
	if (APlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->UseUltimate();
	}
}

APlayerCharacter* ATopDownPlayerController::GetPlayerCharacter() const
{
	return Cast<APlayerCharacter>(GetPawn());
}
