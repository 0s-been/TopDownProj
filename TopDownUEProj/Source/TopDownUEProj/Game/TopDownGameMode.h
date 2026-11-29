#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TopDownGameMode.generated.h"

class AEnemyBase;
class AHealthPickup;
class AMeshBurst;
class APickupBase;
class UAudioComponent;
class USoundBase;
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

	/**
	 * 이 종류를 한 번 낸 뒤 다시 낼 수 있을 때까지의 시간(초). 0이면 제한 없음.
	 * 게임 시작 직후에도 이 시간이 지나야 처음 나온다. 엘리트처럼 "가끔 나오는 강한 적"에 쓴다.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0", Units = "s"))
	float SpawnCooldown = 0.f;

	// 이 종류가 동시에 살아 있을 수 있는 최대 수. 0이면 제한 없음(전체 MaxAliveEnemies만 적용).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	int32 MaxAlive = 0;

	// 한 번에 몇 마리를 붙여서 낼지. 무리 짓는 적(러너)은 3처럼 둔다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "1"))
	int32 GroupSize = 1;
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

	// 스폰 테이블을 정하고 종류별 쿨다운을 지금부터 다시 센다. StartPlay와 테스트에서 쓴다.
	void SetSpawnTable(const TArray<FEnemySpawnEntry>& Table);

	// 회복 아이템을 Location에 만든다. 확률 판정 없이 바로 만든다(확률은 HandleEnemyDeath에서 본다).
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	AHealthPickup* SpawnHealthPickupAt(const FVector& Location);

	// 탄약 아이템을 Location에 만든다 (확률 판정 없이)
	APickupBase* SpawnAmmoPickupAt(const FVector& Location, bool bBurning = false);

	// 사망 팝: 적 데이터의 색·크기로 큐브 조각을 터뜨리고 몸을 숨긴다. 적이 죽으면 HandleEnemyDeath가 부른다.
	AMeshBurst* SpawnDeathPop(AActor* DeadActor);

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

	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	TSubclassOf<APickupBase> AmmoPickupClass;

	// 처치 시 탄약 아이템 확률 (회복 아이템이 안 떨어졌을 때만 굴린다: 한 번에 하나만 떨어진다)
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", ClampMax = "1"))
	float AmmoDropChance = 0.15f;

	// 탄약이 떨어질 때, 그중 이 확률로 불타는 탄약이 대신 떨어진다 (따로 굴리는 확률이 아니라 탄약 드롭 안에서 나뉜다)
	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	TSubclassOf<APickupBase> BurningAmmoPickupClass;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", ClampMax = "1"))
	float BurningAmmoChance = 0.2f;

	/**
	 * 적이 죽을 때 몸이 큐브 조각으로 "팝" 하고 흩어지는 효과. 모든 적의 사망 연출을 여기(GameMode의 사망 처리) 한 곳에서 낸다.
	 * 색과 크기 배율은 적 데이터(UEnemyData::DeathColor/DeathPopScale)에 미리 정해 두고, 조각 크기 분포는 BP의 PresetSizes를 쓴다.
	 * 죽을 때 계산하는 것은 위치·방향 난수뿐이다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Effect")
	TSubclassOf<AMeshBurst> DeathPopClass;

	// 게임 중 BGM (루프 설정된 SoundWave). 게임 오버가 되면 서서히 줄인다.
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> BackgroundMusic;

	UPROPERTY(EditDefaultsOnly, Category = "Sound", meta = (ClampMin = "0", ClampMax = "1"))
	float MusicVolume = 0.4f;

	/**
	 * 플레이어가 적을 처치했을 때 회복 아이템이 떨어질 확률(0~1).
	 * 처치의 보상으로 회복을 주면, 체력이 낮을 때 도망치기보다 싸우게 만드는 압력이 된다.
	 * 적 체력을 올린 뒤 회복이 너무 넉넉하지 않도록 7.5%로 낮췄다(플레이 테스트 피드백).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", ClampMax = "1"))
	float PickupDropChance = 0.075f;

private:
	// 타이머 콜백: 플레이어 위치 주변에 한 마리 스폰을 시도한다.
	void HandleSpawnTimer();

	// 지금 낼 수 있는 항목(쿨다운, 종류별 최대 수) 중에서 비율에 따라 하나 고른다. 없으면 INDEX_NONE.
	int32 PickSpawnEntry() const;

	// 항목 하나를 Center 주변 원형 띠의 빈 자리에 스폰한다(실패하면 nullptr).
	AEnemyBase* SpawnOneAround(TSubclassOf<AEnemyBase> EnemyClass, const FVector& Center, float RadiusMin, float RadiusMax);

	int32 GetAliveCountOf(UClass* EnemyClass) const;

	FTimerHandle SpawnTimer;
	int32 AliveEnemyCount = 0;

	// 종류별 살아 있는 수와 다음에 낼 수 있는 시각 (스폰 테이블 항목 클래스 기준)
	TMap<TObjectPtr<UClass>, int32> AliveByClass;
	TMap<TObjectPtr<UClass>, double> NextSpawnTimeByClass;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	UFUNCTION()
	void HandlePlayerDeath(UHealthComponent* HealthComponent, AController* Killer);

	UFUNCTION()
	void HandleEnemyDeath(UHealthComponent* HealthComponent, AController* Killer);

	ATopDownGameState* GetTopDownGameState() const;
};
