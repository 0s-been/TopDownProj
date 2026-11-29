#include "Game/MainMenuPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/MenuWidgets.h"

AMainMenuPlayerController::AMainMenuPlayerController()
{
	bShowMouseCursor = true;
}

void AMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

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

void AMainMenuPlayerController::StartGame()
{
	UGameplayStatics::OpenLevel(this, GameLevelName);
}

void AMainMenuPlayerController::QuitToDesktop()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
