#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TopDownHUD.generated.h"

class UGameOverWidget;
class UHUDViewModel;
class UHUDWidget;
class UPauseMenuWidget;

/**
 * UI 생성과 소유. HANDOFF의 Gameplay Framework 역할 배치: "HUD: UI 생성과 소유".
 *
 * - 게임 중 HUD 위젯과 ViewModel을 만들고, ViewModel을 플레이어/GameState에 연결한다.
 * - 일시정지, 게임 오버 화면을 띄우고 내린다. 언제 띄울지는 PlayerController가 정한다(입력과 화면 전환 담당).
 * - 플레이어 폰은 HUD보다 늦게 생길 수 있으므로 Tick에서 현재 폰을 확인하고 바뀌면 다시 연결한다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ATopDownHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATopDownHUD();

	void ShowPauseMenu(bool bShow);
	void ShowGameOver(int32 KillCount);

	UHUDViewModel* GetViewModel() const { return ViewModel; }
	UHUDWidget* GetHUDWidget() const { return HUDWidget; }
	bool IsPauseMenuShown() const;
	bool IsGameOverShown() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UHUDWidget> HUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UPauseMenuWidget> PauseMenuClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UGameOverWidget> GameOverClass;

private:
	// 현재 조종 중인 폰과 GameState에 ViewModel을 연결한다. 이미 연결돼 있으면 아무것도 하지 않는다.
	void BindViewModel();

	UPROPERTY(Transient)
	TObjectPtr<UHUDViewModel> ViewModel;

	UPROPERTY(Transient)
	TObjectPtr<UHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<UGameOverWidget> GameOver;
};
