#include "Game/MainMenuPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/WidgetComponent.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TopDownUEProj.h"
#include "UI/MenuWidgets.h"

AMainMenuPlayerController::AMainMenuPlayerController()
{
	bShowMouseCursor = true;
	// 걷는 캐릭터에 빙의해도 카메라는 우리가 만든 옆모습 카메라에 둔다 (캐릭터의 탑다운 카메라로 넘어가지 않게)
	bAutoManageActiveCameraTarget = false;
}

void AMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		SetupBackground();
	}

	if (MainMenuClass && IsLocalController())
	{
		MainMenu = CreateWidget<UMainMenuWidget>(this, MainMenuClass);
		// UIOnly 입력 모드는 포커스를 받을 위젯이 필요하다. UUserWidget은 기본적으로 포커스를 받지 않아
		// "Attempting to focus Non-Focusable widget" 에러가 났다 (PIE 로그에서 확인).
		MainMenu->SetIsFocusable(true);
		MainMenu->AddToViewport();

		// 메뉴에서는 UI만 입력을 받는다.
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(MainMenu->TakeWidget());
		SetInputMode(InputMode);
	}

	if (MenuMusic)
	{
		UGameplayStatics::SpawnSound2D(this, MenuMusic, 0.35f);
	}
}

void AMainMenuPlayerController::SetupBackground()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 기본 맵을 이 메뉴 맵 안에 그대로 불러온다. 걷는 캐릭터가 바닥 위에 서야 하므로 다 불러올 때까지 기다린다.
	if (!BackgroundLevel.IsNull())
	{
		bool bLoaded = false;
		ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this, BackgroundLevel, FVector::ZeroVector, FRotator::ZeroRotator, bLoaded);
		if (bLoaded)
		{
			UGameplayStatics::FlushLevelStreaming(this);
		}
		else
		{
			UE_LOG(LogTopDown, Warning, TEXT("메인 메뉴 배경 맵을 불러오지 못했습니다: %s"), *BackgroundLevel.ToString());
		}
	}

	if (WalkerClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Walker = World->SpawnActor<ACharacter>(WalkerClass, FTransform(FRotator::ZeroRotator, WalkStart), Params);
	}
	if (ACharacter* W = Walker.Get())
	{
		// 게임 모드가 만든 기본 폰이 있으면 치운다
		APawn* DefaultPawn = GetPawn();
		Possess(W);
		if (DefaultPawn && DefaultPawn != W)
		{
			DefaultPawn->Destroy();
		}
		W->GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
		// 머리 위 체력바, 발밑 링, 탄 표시 같은 게임 UI는 메뉴 배경에 필요 없다
		TArray<UWidgetComponent*> Widgets;
		W->GetComponents(Widgets);
		for (UWidgetComponent* Widget : Widgets)
		{
			Widget->SetVisibility(false, true);
		}
	}

	FActorSpawnParameters CameraParams;
	CameraParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	MenuCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, CameraParams);
	if (ACameraActor* Camera = MenuCamera.Get())
	{
		Camera->GetCameraComponent()->SetFieldOfView(CameraFOV);
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		// 캐릭터에 붙여서 같은 프레임에 같이 움직인다 (컨트롤러 Tick에서 따라가면 이동보다 먼저 돌아 한 프레임씩 뒤처졌다).
		// 회전은 절대값으로 둬서 캐릭터가 방향을 틀어도 옆모습 구도가 흔들리지 않게 한다.
		if (ACharacter* W = Walker.Get())
		{
			Camera->AttachToActor(W, FAttachmentTransformRules::KeepWorldTransform);
			Camera->GetRootComponent()->SetUsingAbsoluteRotation(true);
		}
		UpdateCamera();
		SetViewTarget(Camera);
	}
}

void AMainMenuPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateWalk(DeltaTime);
}

void AMainMenuPlayerController::UpdateWalk(float DeltaTime)
{
	ACharacter* W = Walker.Get();
	if (!W)
	{
		return;
	}
	// 끝까지 쉬지 않고 오른쪽으로 걷는다
	W->AddMovementInput(FVector::ForwardVector, 1.f);

	if (LoopFadeRemaining <= 0.f && W->GetActorLocation().X >= WalkEndX)
	{
		// 끝에 닿으면 화면을 어둡게 가리고(이어 붙는 순간이 보이지 않게) 처음 자리로 돌아간다
		LoopFadeRemaining = LoopFadeTime;
		if (PlayerCameraManager)
		{
			PlayerCameraManager->StartCameraFade(0.f, 1.f, LoopFadeTime, FLinearColor::Black, false, true);
		}
	}
	else if (LoopFadeRemaining > 0.f)
	{
		LoopFadeRemaining -= DeltaTime;
		if (LoopFadeRemaining <= 0.f)
		{
			LoopFadeRemaining = 0.f;
			const FVector Now = W->GetActorLocation();
			W->SetActorLocation(FVector(WalkStart.X, WalkStart.Y, Now.Z), false, nullptr, ETeleportType::TeleportPhysics);
			if (PlayerCameraManager)
			{
				PlayerCameraManager->StartCameraFade(1.f, 0.f, LoopFadeTime, FLinearColor::Black, false, false);
			}
		}
	}
	UpdateCamera();
}

void AMainMenuPlayerController::UpdateCamera()
{
	ACameraActor* Camera = MenuCamera.Get();
	ACharacter* W = Walker.Get();
	if (!Camera || !W)
	{
		return;
	}
	// 걷는 방향(+X)에 수직인 -Y 쪽에서 +Y를 본다. 캐릭터에 붙어 있으므로 캐릭터는 늘 화면 가운데.
	// 붙어 있어도 캐릭터가 돌면 상대 위치가 같이 돌아가므로, 매 프레임 월드 기준 오프셋으로 다시 맞춘다.
	const FVector Target = W->GetActorLocation();
	Camera->SetActorLocationAndRotation(Target + FVector(0.f, -CameraDistance, CameraHeight), FRotator(CameraPitch, 90.f, 0.f));
}

void AMainMenuPlayerController::StartGame()
{
	UE_LOG(LogTopDown, Log, TEXT("메인 메뉴: 시작 → %s"), *GameLevelName.ToString());
	// 짧은 이름("L_Arena")으로 열면, 메뉴 배경으로 불러온 같은 맵의 사본(/Game/Maps/L_Arena_LevelInstance_N)이
	// 메모리에 있어서 그쪽으로 해석돼 이동에 실패했다. 전체 경로로 연다.
	const FString Name = GameLevelName.ToString();
	const FString Path = Name.StartsWith(TEXT("/")) ? Name : FString::Printf(TEXT("/Game/Maps/%s"), *Name);
	UGameplayStatics::OpenLevel(this, FName(*Path));
}

void AMainMenuPlayerController::QuitToDesktop()
{
	UE_LOG(LogTopDown, Log, TEXT("메인 메뉴: 종료"));
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
