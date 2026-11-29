#include "UI/TopDownHUD.h"

#include "Blueprint/UserWidget.h"
#include "Character/PlayerCharacter.h"
#include "Engine/World.h"
#include "Game/TopDownGameState.h"
#include "GameFramework/PlayerController.h"
#include "UI/HUDViewModel.h"
#include "UI/HUDWidget.h"
#include "UI/MenuWidgets.h"

namespace
{
	// 화면에 쌓이는 순서. 숫자가 클수록 위에 그려진다.
	constexpr int32 HUDZOrder = 0;
	constexpr int32 MenuZOrder = 10;
}

ATopDownHUD::ATopDownHUD()
{
	// 쿨타임 값을 매 프레임 ViewModel에 넣는다.
	PrimaryActorTick.bCanEverTick = true;
}

void ATopDownHUD::BeginPlay()
{
	Super::BeginPlay();

	ViewModel = NewObject<UHUDViewModel>(this);

	APlayerController* PC = GetOwningPlayerController();
	if (PC && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UHUDWidget>(PC, HUDWidgetClass);
		HUDWidget->SetViewModel(ViewModel);
		HUDWidget->AddToViewport(HUDZOrder);
	}
	BindViewModel();
}

void ATopDownHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	BindViewModel();
	if (ViewModel)
	{
		ViewModel->UpdateCooldowns(Cast<APlayerCharacter>(GetOwningPawn()));
	}
}

void ATopDownHUD::BindViewModel()
{
	if (!ViewModel)
	{
		return;
	}
	// 두 함수 모두 같은 대상이면 아무것도 하지 않으므로 매 프레임 불러도 된다.
	ViewModel->BindPlayer(Cast<APlayerCharacter>(GetOwningPawn()));
	ViewModel->BindGameState(GetWorld()->GetGameState<ATopDownGameState>());
}

void ATopDownHUD::ShowPauseMenu(bool bShow)
{
	APlayerController* PC = GetOwningPlayerController();
	if (bShow)
	{
		if (!PauseMenu && PC && PauseMenuClass)
		{
			PauseMenu = CreateWidget<UPauseMenuWidget>(PC, PauseMenuClass);
		}
		if (PauseMenu && !PauseMenu->IsInViewport())
		{
			PauseMenu->AddToViewport(MenuZOrder);
		}
	}
	else if (PauseMenu)
	{
		PauseMenu->RemoveFromParent();
	}
}

void ATopDownHUD::ShowGameOver(int32 KillCount)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!GameOver && PC && GameOverClass)
	{
		GameOver = CreateWidget<UGameOverWidget>(PC, GameOverClass);
	}
	if (GameOver)
	{
		GameOver->SetKillCount(KillCount);
		if (!GameOver->IsInViewport())
		{
			GameOver->AddToViewport(MenuZOrder);
		}
	}
	// 게임 오버 화면과 겹치지 않게 일시정지 화면은 내린다.
	ShowPauseMenu(false);
}

bool ATopDownHUD::IsPauseMenuShown() const
{
	return PauseMenu && PauseMenu->IsInViewport();
}

bool ATopDownHUD::IsGameOverShown() const
{
	return GameOver && GameOver->IsInViewport();
}
