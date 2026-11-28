#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TopDownGameMode.generated.h"

class ATopDownGameState;
class UHealthComponent;

/**
 * 게임 규칙을 담당한다: 처치 판정, 게임 오버 판정, 재시작. 적 스폰은 3단계에서 추가한다.
 *
 * - 플레이어와 적의 HealthComponent에서 OnDeath를 직접 구독한다.
 *   캐릭터가 GameMode를 찾아서 "나 죽었어"라고 알리는 방식보다 결합이 적다.
 *   캐릭터는 게임 규칙을 모르고, GameMode는 HealthComponent만 안다.
 * - 결과 상태(처치 수, 게임 오버)는 ATopDownGameState에 기록한다.
 */
UCLASS()
class TOPDOWNUEPROJ_API ATopDownGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATopDownGameMode();

	/**
	 * 적을 등록해서 사망을 추적한다. 적을 스폰한 직후 호출한다.
	 * HealthComponent가 없는 액터는 무시한다.
	 */
	UFUNCTION(BlueprintCallable, Category = "Game")
	void RegisterEnemy(AActor* Enemy);

	// 현재 레벨을 다시 연다. 레벨을 새로 로드하면 모든 상태가 초기화되므로 별도의 리셋 코드가 필요 없다.
	UFUNCTION(BlueprintCallable, Category = "Game")
	void RestartGame();

protected:
	// 플레이어 폰이 생성될 때마다 엔진이 호출한다. 여기서 플레이어의 사망을 구독한다.
	virtual void SetPlayerDefaults(APawn* PlayerPawn) override;

private:
	UFUNCTION()
	void HandlePlayerDeath(UHealthComponent* HealthComponent, AController* Killer);

	UFUNCTION()
	void HandleEnemyDeath(UHealthComponent* HealthComponent, AController* Killer);

	ATopDownGameState* GetTopDownGameState() const;
};
