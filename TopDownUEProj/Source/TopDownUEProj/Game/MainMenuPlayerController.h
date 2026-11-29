#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuPlayerController.generated.h"

class UMainMenuWidget;
class USoundBase;

/**
 * 메인 메뉴 맵(L_MainMenu)의 컨트롤러. 메뉴 위젯을 띄우고 버튼 동작(시작/종료)을 처리한다.
 * 게임 중 컨트롤러(ATopDownPlayerController)와 나눈 이유: 메뉴에는 폰, 조준, 전투 입력이 없다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMainMenuPlayerController();

	void StartGame();
	void QuitToDesktop();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UMainMenuWidget> MainMenuClass;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> MenuMusic;

	// 시작 버튼을 누르면 열 게임 맵
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	FName GameLevelName = TEXT("L_Arena");

private:
	UPROPERTY(Transient)
	TObjectPtr<UMainMenuWidget> MainMenu;
};
