#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TopDownPlayerController.generated.h"

class APlayerCharacter;
class ATopDownHUD;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * 입력, 커서 조준, UI 전환(일시정지, 게임 오버)을 담당한다.
 *
 * - Enhanced Input 에셋(IMC, IA)은 BP_TopDownPlayerController에서 지정한다.
 *   C++에서 에셋 경로를 하드코딩하지 않기 위해서다.
 * - 입력을 해석해서 APlayerCharacter의 행동 함수를 호출하기만 한다. 행동 규칙(쿨다운, 판정)은 캐릭터가 가진다.
 * - "언제 어떤 화면을 띄울지"와 입력 모드 전환을 정하고, 위젯 생성은 ATopDownHUD에 맡긴다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ATopDownPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATopDownPlayerController();

	/**
	 * 일시정지를 켜고 끈다. 게임 오버 상태에서는 켜지 않는다.
	 * 일시정지 중에는 마우스로 메뉴를 누를 수 있도록 입력 모드를 게임+UI로 바꾼다.
	 */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetGamePaused(bool bPause);

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void RestartGameLevel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void QuitToDesktop();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	// Axis2D. X = 좌우(D/A), Y = 앞뒤(W/S)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MeleeAttackAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ShotgunAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> DashAction;

	// 필살기 (R)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> UltimateAction;

	// 일시정지 토글. IA 에셋의 bTriggerWhenPaused를 켜 둬야 일시정지 중에도 다시 눌러 풀 수 있다.
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	FName MainMenuLevelName = TEXT("L_MainMenu");

private:
	void OnMove(const FInputActionValue& Value);
	void OnMeleePressed();
	void OnMeleeReleased();
	void OnShotgun();
	void OnDash();
	void OnUltimate();
	void OnPause();

	// GameState의 OnGameOver에 연결된다. 게임 오버 화면을 띄우고 입력을 UI로 바꾼다.
	UFUNCTION()
	void HandleGameOver();

	// 커서가 가리키는 바닥 지점을 구해서 캐릭터에 알려 준다 (필살기 방향).
	void UpdateAim();

	// 게임 중 입력 모드(마우스 캡처 첫 클릭을 소모하지 않음)로 되돌린다.
	void ApplyGameInputMode();

	APlayerCharacter* GetPlayerCharacter() const;
	ATopDownHUD* GetTopDownHUD() const;

	bool bGameOver = false;
};
