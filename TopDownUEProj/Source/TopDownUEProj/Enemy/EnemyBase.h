#pragma once

#include "CoreMinimal.h"
#include "Character/TopDownCharacterBase.h"
#include "Enemy/EnemyData.h"
#include "EnemyBase.generated.h"

class AAreaIndicator;
class UEnemyData;
class USoundBase;

/**
 * 공통 적 클래스. 근거리/원거리/엘리트는 UEnemyData의 AttackType으로 구분한다.
 *
 * - "몸과 행동"만 가진다: 데이터 적용, 공격 시작 → 판정 → 쿨다운.
 *   "언제 쫓고 언제 공격할지"는 AEnemyAIController가 정한다. 다만 "어떤 공격을 쓸지"는 적 자신이 고른다
 *   (TryStartAttack). 패턴 선택 규칙이 적 종류의 데이터에 묶여 있기 때문이다.
 * - 공격 진행은 타이머가 아니라 "판정 시각"을 기록해 두고 UpdateAttack에서 확인한다.
 *   무적 시간, 쿨다운과 같은 방식이다. 상태가 단순하고, 일시정지 중에는 월드 시간과 함께 멈춘다.
 * - 데미지는 플레이어가 조종하는 폰에만 준다. 적끼리는 서로 맞지 않는다.
 *
 * 엘리트(Brute) 패턴:
 * - 돌진: 제자리에서 ChargeWindup(0.5초) 동안 기를 모으고(바닥에 경로 표시), 그때 정한 방향으로 곧게 달린다.
 *   달리는 동안에는 경직에 걸리지 않는다(슈퍼아머). 경로 위의 플레이어에게 한 번 데미지를 준다.
 * - 내려찍기: 주변 SlamRadius 원(바닥에 차오르는 원 표시)이 다 차면 원 안의 플레이어에게 데미지.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AEnemyBase : public ATopDownCharacterBase
{
	GENERATED_BODY()

public:
	AEnemyBase();

	UFUNCTION(BlueprintPure, Category = "Enemy")
	const UEnemyData* GetEnemyData() const { return EnemyData; }

	// 살아 있고, 공격 중이 아니고, 쿨다운이 끝났는지
	bool CanStartAttack() const;

	/**
	 * 대상과의 거리와 쿨다운을 보고 쓸 수 있는 공격이 있으면 시작한다. AI가 매 프레임 호출한다.
	 * @return 공격을 시작했으면 true
	 */
	bool TryStartAttack(AActor* Target);

	// 대상과의 거리로 고른 패턴을 시작한다. 근거리/원거리 적은 항상 기본 공격이다.
	void StartAttack(AActor* Target);

	// 판정 시각이 지났으면 공격을 실행하고, 돌진 중이면 돌진을 진행한다. AI 컨트롤러가 매 프레임 호출한다.
	void UpdateAttack();

	// 공격 준비 중이거나 돌진 중이거나 탄을 뿌리는 중
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsAttacking() const { return bAttackPending || bCharging || bSprinkling; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsCharging() const { return bCharging; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	EEnemyAttackPattern GetCurrentPattern() const { return CurrentPattern; }

	// 돌진 방향 (기를 모으기 시작할 때 정해진다)
	FVector GetChargeDirection() const { return ChargeDirection; }

	// 경직 중인지 (HitReactionComponent). 돌진 중에는 슈퍼아머라 경직되지 않는다.
	bool IsStaggered() const;

	/**
	 * 준비 중인 공격을 취소한다. 경직이 걸리면 AI가 호출한다.
	 * 플레이어가 먼저 때리면 적의 공격을 끊을 수 있게 해서 "선공"에 보상을 준다. 돌진 중에는 취소되지 않는다.
	 */
	void CancelAttack();

	// 근거리/원거리: 공격 사거리. 엘리트: 내려찍기 시작 거리
	float GetAttackRange() const;

	// AI가 이 거리 안에서는 더 다가가지 않고 멈춘다.
	float GetStopDistance() const;

	// AI가 대상을 계속 바라봐야 하는지. 돌진은 방향이 고정되므로 기를 모으는 동안과 달리는 동안에는 돌지 않는다.
	bool ShouldFaceTarget() const;

	// 지금 떠 있는 공격 예고 표시 (테스트용)
	const AAreaIndicator* GetTelegraph() const { return Telegraph.Get(); }

	// 포격형: 스프링클러로 탄을 뿌리는 중인지, 레이저 방향
	bool IsSprinkling() const { return bSprinkling; }
	FVector GetLaserDirection() const { return LaserDirection; }

protected:
	virtual void BeginPlay() override;
	virtual void HandleDeath(AController* Killer) override;

	// 공격 준비가 시작될 때 (텔레그래프 연출: 색 변화, 소리 등)
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy", meta = (DisplayName = "On Attack Windup"))
	void ReceiveAttackWindup();

	// 판정 또는 발사가 실제로 일어났을 때
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy", meta = (DisplayName = "On Attack Performed"))
	void ReceiveAttackPerformed();

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	TObjectPtr<UEnemyData> EnemyData;

	// 공격 준비가 시작될 때 (텔레그래프)
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> WindupSound;

	// 판정/발사 순간
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> AttackSound;

	// 엘리트: 돌진을 시작하는 순간
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ChargeSound;

	// 엘리트: 내려찍기 판정 순간
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> SlamSound;

	// 포격형: 포탄 발사, 스프링클러 시작, 레이저 발사
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> MortarLaunchSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> SprinklerSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> LaserFireSound;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	FLinearColor LaserColor = FLinearColor(1.f, 0.15f, 0.6f);

	// 바닥 범위 표시 (엘리트의 돌진 경로, 내려찍기 원). 비워 두면 표시하지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	TSubclassOf<AAreaIndicator> AreaIndicatorClass;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	FLinearColor TelegraphColor = FLinearColor(1.f, 0.12f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	FLinearColor ImpactColor = FLinearColor(1.f, 0.55f, 0.1f);

	// 공격 준비 중 몸이 빛나는 세기 (M_Character의 Glow). 플레이어가 "곧 때린다"를 눈으로 알 수 있게 한다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy", meta = (ClampMin = "0"))
	float WindupGlow = 0.8f;

	// 사망 후 액터가 사라질 때까지의 시간(초). 사망 연출이 보일 만큼만 둔다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy", meta = (ClampMin = "0.01", Units = "s"))
	float CorpseLifeSpan = 0.5f;

private:
	// 대상과의 거리로 지금 쓸 수 있는 패턴을 고른다. 없으면 None.
	EEnemyAttackPattern ChoosePattern(const AActor* Target) const;
	void BeginPattern(AActor* Target, EEnemyAttackPattern Pattern);
	float GetWindupFor(EEnemyAttackPattern Pattern) const;

	void PerformMeleeAttack();
	void PerformRangedAttack();
	void PerformSlam();
	void BeginCharge();
	void UpdateCharge();
	void EndCharge();

	void ClearTelegraph();
	float GetFeetZ() const;

	// 포격형 패턴
	EEnemyAttackPattern ChooseArtilleryPattern() const;
	void PerformMortar();
	void BeginSprinkler();
	void UpdateSprinkler();
	void EndSprinkler();
	void PerformLaser();

	// 플레이어가 조종하는 폰인지. 적의 공격은 이 대상에게만 데미지를 준다.
	static bool IsPlayerTarget(const AActor* Actor);

	TWeakObjectPtr<AActor> AttackTarget;
	TWeakObjectPtr<AAreaIndicator> Telegraph;
	EEnemyAttackPattern CurrentPattern = EEnemyAttackPattern::None;
	bool bAttackPending = false;
	double AttackHitTime = 0.0;
	double AttackReadyTime = 0.0;

	// 엘리트 패턴별 쿨다운 끝 시각
	double ChargeReadyTime = 0.0;
	double SlamReadyTime = 0.0;

	// 포격형: 패턴별 쿨다운 끝 시각, 다음에 먼저 써 볼 패턴(돌아가며 쓰기), 스프링클러·레이저 상태
	double MortarReadyTime = 0.0;
	double SprinklerReadyTime = 0.0;
	double LaserReadyTime = 0.0;
	int32 ArtilleryCursor = 0;
	bool bSprinkling = false;
	double SprinkleEndTime = 0.0;
	double NextSprinkleTime = 0.0;
	float SprinkleAngle = 0.f;
	FVector LaserDirection = FVector::ForwardVector;

	bool bCharging = false;
	bool bChargeHitDone = false;
	double ChargeEndTime = 0.0;
	FVector ChargeDirection = FVector::ForwardVector;
};
