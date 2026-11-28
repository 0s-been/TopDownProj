#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TopDownGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKillCountChangedSignature, int32, NewKillCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnGameOverSignature);

/**
 * 판 전체의 상태(처치 수, 게임 오버 여부)를 가진다.
 *
 * - 규칙(언제 처치로 셀지, 언제 게임 오버인지)은 GameMode가 정하고, 결과 상태만 여기에 둔다.
 *   UI(HUD ViewModel, 게임 오버 화면)는 GameMode가 아니라 이 클래스를 구독한다.
 *   상태와 규칙을 나누는 것이 언리얼 Gameplay Framework에서 정한 역할 분담이기 때문이다.
 * - 싱글 플레이라서 리플리케이션은 설정하지 않는다.
 */
UCLASS()
class TOPDOWNUEPROJ_API ATopDownGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	// 처치 수를 1 늘린다. GameMode만 호출한다.
	void AddKill();

	// 게임 오버 상태로 바꾼다. 여러 번 호출해도 OnGameOver는 한 번만 호출된다.
	void SetGameOver();

	UFUNCTION(BlueprintPure, Category = "Game")
	int32 GetKillCount() const { return KillCount; }

	UFUNCTION(BlueprintPure, Category = "Game")
	bool IsGameOver() const { return bGameOver; }

	UPROPERTY(BlueprintAssignable, Category = "Game")
	FOnKillCountChangedSignature OnKillCountChanged;

	UPROPERTY(BlueprintAssignable, Category = "Game")
	FOnGameOverSignature OnGameOver;

private:
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Game")
	int32 KillCount = 0;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Game")
	bool bGameOver = false;
};
