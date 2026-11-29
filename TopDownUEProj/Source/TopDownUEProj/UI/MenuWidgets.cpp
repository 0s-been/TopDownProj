#include "UI/MenuWidgets.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Game/MainMenuPlayerController.h"
#include "Game/TopDownPlayerController.h"

void UTopDownMenuWidget::PlayClick()
{
	if (ClickSound)
	{
		// bIsUISound = true: 일시정지 중에도 재생된다
		UGameplayStatics::PlaySound2D(this, ClickSound, 1.f, 1.f, 0.f, nullptr, nullptr, true);
	}
}

// ---- 메인 메뉴 ----

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (StartButton)
	{
		StartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStart);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQuit);
	}
}

void UMainMenuWidget::HandleStart()
{
	PlayClick();
	if (AMainMenuPlayerController* PC = GetOwningPlayer<AMainMenuPlayerController>())
	{
		PC->StartGame();
	}
}

void UMainMenuWidget::HandleQuit()
{
	PlayClick();
	if (AMainMenuPlayerController* PC = GetOwningPlayer<AMainMenuPlayerController>())
	{
		PC->QuitToDesktop();
	}
}

// ---- 일시정지 ----

void UPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleResume);
	}
	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMainMenu);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQuit);
	}
}

void UPauseMenuWidget::HandleResume()
{
	PlayClick();
	if (ATopDownPlayerController* PC = GetOwningPlayer<ATopDownPlayerController>())
	{
		PC->SetGamePaused(false);
	}
}

void UPauseMenuWidget::HandleMainMenu()
{
	PlayClick();
	if (ATopDownPlayerController* PC = GetOwningPlayer<ATopDownPlayerController>())
	{
		PC->ReturnToMainMenu();
	}
}

void UPauseMenuWidget::HandleQuit()
{
	PlayClick();
	if (ATopDownPlayerController* PC = GetOwningPlayer<ATopDownPlayerController>())
	{
		PC->QuitToDesktop();
	}
}

// ---- 게임 오버 ----

void UGameOverWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (RestartButton)
	{
		RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRestart);
	}
	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMainMenu);
	}
}

void UGameOverWidget::SetKillCount(int32 KillCount)
{
	if (KillCountText)
	{
		KillCountText->SetText(FText::Format(NSLOCTEXT("TopDownHUD", "GameOverKills", "처치 수: {0}"), FText::AsNumber(KillCount)));
	}
}

void UGameOverWidget::HandleRestart()
{
	PlayClick();
	if (ATopDownPlayerController* PC = GetOwningPlayer<ATopDownPlayerController>())
	{
		PC->RestartGameLevel();
	}
}

void UGameOverWidget::HandleMainMenu()
{
	PlayClick();
	if (ATopDownPlayerController* PC = GetOwningPlayer<ATopDownPlayerController>())
	{
		PC->ReturnToMainMenu();
	}
}
