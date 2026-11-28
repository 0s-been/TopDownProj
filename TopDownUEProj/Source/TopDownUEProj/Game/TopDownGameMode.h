#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TopDownGameMode.generated.h"

class AEnemyBase;
class AHealthPickup;
class ATopDownGameState;
class UHealthComponent;

// 스폰 테이블 한 줄: 어떤 적을 어떤 비율로 낼지
USTRUCT(BlueprintType)
struct FEnemySpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	TSubclassOf<AEnemyBase> EnemyClass;

	// 상대 비율. 근거리 3, 원거리 1이면 4마리 중 3마리꼴로 근거리가 나온다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	float Weight = 1.f;
};

/**
 * 게임 규칙을 담당한다: 적 스폰, 처치 판정, 게임 오버 판정, 재시작.
 *
 * - 스폰: 일정 간격으로, 플레이어 주변 원형 띠(SpawnRadiusMin~Max) 안의 무작위 지점에 적을 낸다.
 *   화면 밖에서 걸어 들어오게 하려고 최소 거리를 둔다. 동시에 살아 있는 적 수는 MaxAliveEnemies로 제한한다.
 *   스폰 지점 아래에 바닥이 있는지 라인 트레이스로 확인한다. 아레나 밖에 생겨서 떨어지지 않게 하기 위해서다.
 *   웨이브 시스템은 MVP 범위 밖이라 넣지 않는다.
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

	/**
	 * Center 주변 원형 띠에 적 한 마리를 스폰하고 등록한다. 타이머가 호출하며, 테스트에서도 직접 호출한다.
	 * 최대 수에 도달했거나, 게임 오버이거나, 바닥이 있는 빈 자리를 찾지 못하면 nullptr을 반환한다.
	 */
	UFUNCTION(BlueprintCallable, Category = "Spawn")
	AEnemyBase* TrySpawnEnemyAround(const FVector& Center);

	UFUNCTION(BlueprintPure, Category = "Spawn")
	int32 GetAliveEnemyCount() const { return AliveEnemyCount; }

	// 회복 아이템을 Location에 만든다. 확률 판정 없이 바로 만든다(확률은 HandleEnemyDeath에서 본다).
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	AHealthPickup* SpawnHealthPickupAt(const FVector& Location);

protected:
	virtual void StartPlay() override;

	// 플레이어 폰이 생성될 때마다 엔진이 호출한다. 여기서 플레이어의 사망을 구독한다.
	virtual void SetPlayerDefaults(APawn* PlayerPawn) override;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	TArray<FEnemySpawnEntry> EnemySpawnTable;

	// false면 자동 스폰을 하지 않는다 (테스트 맵에서 더미만 두고 싶을 때)
	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	bool bAutoSpawnEnemies = true;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn", meta = (ClampMin = "0", Units = "s"))
	float FirstSpawnDelay = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn", meta = (ClampMin = "0.1", Units = "s"))
	float SpawnInterval = 2.f;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn", meta = (ClampMin = "1"))
	int32 MaxAliveEnemies = 12;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn", meta = (ClampMin = "0", Units = "cm"))
	float SpawnRadiusMin = 900.f;

	UPROPERTY(EditDefaultsOnly, Category = "Spawn", meta = (ClampMin = "0", Units = "cm"))
	float SpawnRadiusMax = 1300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	TSubclassOf<AHealthPickup> HealthPickupClass;

	/**
	 * 플레이어가 적을 처치했을 때 회복 아이템이 떨어질 확률(0~1).
	 * 처치의 보상으로 회복을 주면, 체력이 낮을 때 도망치기보다 싸우게 만드는 압력이 된다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", ClampMax = "1"))
	float PickupDropChance = 0.15f;

private:
	// 타이머 콜백: 플레이어 위치 주변에 한 마리 스폰을 시도한다.
	void HandleSpawnTimer();

	// 비율에 따라 적 클래스를 하나 고른다.
	TSubclassOf<AEnemyBase> PickEnemyClass() const;

	FTimerHandle SpawnTimer;
	int32 AliveEnemyCount = 0;

	UFUNCTION()
	void HandlePlayerDeath(UHealthComponent* HealthComponent, AController* Killer);

	UFUNCTION()
	void HandleEnemyDeath(UHealthComponent* HealthComponent, AController* Killer);

	ATopDownGameState* GetTopDownGameState() const;
};
