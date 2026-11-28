#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController.generated.h"

class AEnemyBase;

UENUM(BlueprintType)
enum class EEnemyAIState : uint8
{
	// 할 일이 없음 (대상 없음, 대상 사망, 게임 오버, 자신 사망)
	Idle,
	// 대상에게 다가가는 중
	Chase,
	// 멈춰서 공격하는 중 (준비 시간 포함)
	Attack,
};

/**
 * 적 AI: 추적 → 사거리 안이면 멈추고 공격.
 *
 * - Behavior Tree 대신 상태 3개짜리 C++ 상태 머신으로 만든다.
 *   이 정도 행동에는 BT가 과하고, MCP로는 BT 그래프를 만들 수 없으며(조회만 가능),
 *   C++로 두면 TickBehavior를 직접 호출해서 자동화 테스트로 검증할 수 있다.
 * - 길찾기(NavMesh) 없이 대상 방향으로 직진한다. 장애물 없는 아레나라서 길찾기가 필요 없다.
 *   장애물을 넣게 되면 MoveToActor로 바꾸면 된다.
 * - "언제 무엇을 할지"만 정한다. 공격 판정과 쿨다운은 AEnemyBase가 가진다.
 */
UCLASS()
class TOPDOWNUEPROJ_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AEnemyAIController();

	virtual void Tick(float DeltaSeconds) override;

	// 한 번의 판단. Tick에서 호출하며, 테스트에서도 직접 호출한다.
	EEnemyAIState TickBehavior();

	UFUNCTION(BlueprintPure, Category = "AI")
	EEnemyAIState GetState() const { return State; }

private:
	// 쫓을 대상. 싱글 플레이라서 0번 플레이어의 폰이다.
	APawn* FindTarget() const;

	EEnemyAIState State = EEnemyAIState::Idle;
};
