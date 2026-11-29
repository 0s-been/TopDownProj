#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuWidgets.generated.h"

class UButton;
class USoundBase;
class UTextBlock;

/**
 * 메뉴 위젯들(메인 메뉴, 일시정지, 게임 오버). 각각 WBP_MainMenu, WBP_Pause, WBP_GameOver의 부모 클래스다.
 *
 * - HANDOFF 방침: 버튼뿐이라 ViewModel 없이 PlayerController 함수를 호출한다.
 * - 버튼 클릭 연결은 C++(NativeConstruct)에서 한다. BP 그래프 없이 이름이 맞는 버튼만 있으면 동작한다.
 */

/** 메뉴 위젯 공통: 버튼 클릭음. 일시정지 중에도 들리도록 UI 사운드로 재생한다. */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API UTopDownMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	void PlayClick();

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ClickSound;
};

UCLASS(Abstract)
class TOPDOWNUEPROJ_API UMainMenuWidget : public UTopDownMenuWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

private:
	UFUNCTION()
	void HandleStart();

	UFUNCTION()
	void HandleQuit();
};

UCLASS(Abstract)
class TOPDOWNUEPROJ_API UPauseMenuWidget : public UTopDownMenuWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MainMenuButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

private:
	UFUNCTION()
	void HandleResume();

	UFUNCTION()
	void HandleMainMenu();

	UFUNCTION()
	void HandleQuit();
};

UCLASS(Abstract)
class TOPDOWNUEPROJ_API UGameOverWidget : public UTopDownMenuWidget
{
	GENERATED_BODY()

public:
	void SetKillCount(int32 KillCount);

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KillCountText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RestartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MainMenuButton;

private:
	UFUNCTION()
	void HandleRestart();

	UFUNCTION()
	void HandleMainMenu();
};
