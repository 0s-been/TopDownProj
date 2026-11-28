#pragma once

#include "CoreMinimal.h"
#include "Character/TopDownCharacterBase.h"
#include "EnemyBase.generated.h"

class UEnemyData;

/**
 * 공통 적 클래스. 근거리/원거리는 UEnemyData의 AttackType으로 구분한다.
 *
 * - "몸과 행동"만 가진다: 데이터 적용, 공격 시작 → 판정 → 쿨다운.
 *   "언제 쫓고 언제 공격할지"는 AEnemyAIController가 정한다.
 * - 공격 진행은 타이머가 아니라 "판정 시각"을 기록해 두고 UpdateAttack에서 확인한다.
 *   무적 시간, 쿨다운과 같은 방식이다. 상태가 단순하고, 일시정지 중에는 월드 시간과 함께 멈춘다.
 * - 데미지는 플레이어가 조종하는 폰에만 준다. 적끼리는 서로 맞지 않는다.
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

	// 공격을 시작한다. AttackWindup 뒤에 판정(근거리) 또는 발사(원거리)가 일어난다.
	void StartAttack(AActor* Target);

	// 판정 시각이 지났으면 공격을 실행한다. AI 컨트롤러가 매 프레임 호출한다.
	void UpdateAttack();

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsAttacking() const { return bAttackPending; }

	float GetAttackRange() const;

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

	// 사망 후 액터가 사라질 때까지의 시간(초). 사망 연출이 보일 만큼만 둔다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy", meta = (ClampMin = "0.01", Units = "s"))
	float CorpseLifeSpan = 0.5f;

private:
	void PerformMeleeAttack();
	void PerformRangedAttack();

	// 플레이어가 조종하는 폰인지. 적의 공격은 이 대상에게만 데미지를 준다.
	static bool IsPlayerTarget(const AActor* Actor);

	TWeakObjectPtr<AActor> AttackTarget;
	bool bAttackPending = false;
	double AttackHitTime = 0.0;
	double AttackReadyTime = 0.0;
};
