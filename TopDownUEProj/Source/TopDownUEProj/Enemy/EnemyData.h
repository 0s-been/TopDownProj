#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EnemyData.generated.h"

class AProjectile;
class UDamageType;

UENUM(BlueprintType)
enum class EEnemyAttackType : uint8
{
	// 앞쪽 짧은 범위를 친다
	Melee,
	// 플레이어를 향해 탄을 쏜다
	Ranged,
};

/**
 * 적 종류별 수치. DA_EnemyMelee, DA_EnemyRanged 두 에셋을 만든다.
 *
 * - 근거리/원거리를 파생 클래스가 아니라 AttackType 값으로 구분한다.
 *   상속은 ATopDownCharacterBase 한 단계까지만 두는 규칙을 지키기 위해서다.
 *   둘의 차이는 "공격을 어떻게 처리하는가" 하나뿐이라, 분기 하나로 충분하다.
 * - 수치를 DataAsset에 두면 코드를 고치거나 BP를 열지 않고도 밸런스를 조정할 수 있다.
 */
UCLASS(BlueprintType)
class TOPDOWNUEPROJ_API UEnemyData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
	float MaxHealth = 40.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "cm/s"))
	float MoveSpeed = 350.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	EEnemyAttackType AttackType = EEnemyAttackType::Melee;

	// 이 거리(캐릭터 중심 사이, cm) 안에 들어오면 멈추고 공격을 시작한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "cm"))
	float AttackRange = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0"))
	float AttackDamage = 10.f;

	/**
	 * 공격을 시작한 뒤 실제로 판정(근거리) 또는 발사(원거리)가 일어날 때까지의 시간(초).
	 * 이 동안 적은 멈춰 있다. 플레이어가 보고 대시로 피할 여지를 주는 텔레그래프다.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "s"))
	float AttackWindup = 0.4f;

	// 공격이 끝난 뒤 다음 공격을 시작할 수 있을 때까지의 시간(초)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "s"))
	float AttackCooldown = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack")
	TSubclassOf<UDamageType> AttackDamageType;

	// 근거리 판정 구의 반지름(cm). 구의 중심은 적 앞쪽 AttackRange의 절반 위치다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Melee"))
	float MeleeHitRadius = 120.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Ranged", meta = (EditCondition = "AttackType == EEnemyAttackType::Ranged"))
	TSubclassOf<AProjectile> ProjectileClass;

	// 탄 속도(cm/s). 플레이어가 보고 피할 수 있도록 플레이어 걷기 속도의 1.5배 정도로 둔다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Ranged", meta = (ClampMin = "0", Units = "cm/s",
		EditCondition = "AttackType == EEnemyAttackType::Ranged"))
	float ProjectileSpeed = 900.f;
};
