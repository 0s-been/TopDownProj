#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EnemyData.generated.h"

class AMortarShell;
class AProjectile;
class UDamageType;

UENUM(BlueprintType)
enum class EEnemyAttackType : uint8
{
	// 앞쪽 짧은 범위를 친다
	Melee,
	// 플레이어를 향해 탄을 쏜다
	Ranged,
	// 엘리트: 패턴 두 개를 거리로 고른다. 멀면 돌진(제자리에서 기를 모은 뒤 직선 돌진), 가까우면 주변 원형 내려찍기
	Brute,
	// 원거리 엘리트(포격형): 멀리 떨어져서 곡사 포탄, 스프링클러 탄막, 일자 레이저를 돌아가며 쓴다.
	// 플레이어가 먼저 파고들어 잡아야 하는 목표 역할
	Artillery,
};

// 엘리트가 지금 쓰는 패턴 (Melee/Ranged 적은 항상 Basic)
UENUM(BlueprintType)
enum class EEnemyAttackPattern : uint8
{
	None,
	Basic,
	Charge,
	Slam,
	// 포격형 엘리트
	Mortar,
	Sprinkler,
	Laser,
};

/**
 * 적 종류별 수치. DA_EnemyMelee, DA_EnemyRanged, DA_EnemyRunner(러너, Melee 타입), DA_EnemyBrute(엘리트).
 *
 * - 근거리/원거리/엘리트를 파생 클래스가 아니라 AttackType 값으로 구분한다.
 *   상속은 ATopDownCharacterBase 한 단계까지만 두는 규칙을 지키기 위해서다.
 *   차이는 "공격을 어떻게 처리하는가"뿐이라, 분기로 충분하다. 러너처럼 수치만 다른 적은 에셋만 늘린다.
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

	// ---- 엘리트(Brute) 패턴 ----
	// 돌진: 대상이 이 거리 안(그리고 내려찍기 거리 밖)에 있으면 돌진을 시작한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeTriggerRange = 1100.f;

	// 제자리에서 기를 모으는 시간. 이 동안 돌진 경로가 바닥에 표시된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeWindup = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "1", Units = "cm/s",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeSpeed = 2200.f;

	// 돌진 거리. 기를 모을 때의 방향으로 이만큼 곧게 달린다(도중에 방향을 틀지 않는다 → 옆으로 피할 수 있다).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeDistance = 1200.f;

	// 돌진 판정 폭(캡슐 반지름에 더함)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeHitRadius = 40.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "0",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeDamage = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float ChargeCooldown = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Charge", meta = (EditCondition = "AttackType == EEnemyAttackType::Brute"))
	TSubclassOf<UDamageType> ChargeDamageType;

	// 내려찍기: 대상이 이 거리 안에 있으면 시작한다. 판정은 자기 주변 SlamRadius 원.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Slam", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float SlamTriggerRange = 280.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Slam", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float SlamRadius = 330.f;

	// 내려찍기 준비 시간. 원이 차오르는 동안 범위 밖으로 나가면 피할 수 있다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Slam", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float SlamWindup = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Slam", meta = (ClampMin = "0",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float SlamDamage = 25.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Slam", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Brute"))
	float SlamCooldown = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Brute|Slam", meta = (EditCondition = "AttackType == EEnemyAttackType::Brute"))
	TSubclassOf<UDamageType> SlamDamageType;

	// 플레이어가 처치했을 때 필살기 게이지에 더하는 점수 (필요 점수는 UUltimateComponent::ChargeRequired)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ultimate", meta = (ClampMin = "0"))
	float UltimateCharge = 1.f;

	// ---- 사망 연출 (GameMode가 한 곳에서 낸다) ----
	// 몸이 터질 때 큐브 조각 색 (몸 기본색과 맞춘다)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death")
	FLinearColor DeathColor = FLinearColor(0.8f, 0.1f, 0.08f);

	// 조각 크기·퍼지는 속도 배율 (몸 크기에 맞춘다: 러너는 작게, 엘리트는 크게)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death", meta = (ClampMin = "0.1"))
	float DeathPopScale = 1.f;

	// ---- 포격형 엘리트(Artillery) 패턴 ----
	// 이 거리 안에 대상이 있으면 패턴을 쓴다 (멈춰 서는 거리는 AttackRange)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float ArtilleryRange = 1700.f;

	// 곡사 포탄: 대상 자리(와 주변)로 포물선을 그리며 날아가 떨어진 곳에서 원형 폭발. 떨어질 자리는 미리 바닥에 표시된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	TSubclassOf<AMortarShell> MortarShellClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "1",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	int32 MortarShellCount = 3;

	// 첫 발은 대상 자리, 나머지는 이 반경 안 무작위 자리
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float MortarSpread = 260.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "0.1", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float MortarFlightTime = 1.1f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float MortarRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "0",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float MortarDamage = 15.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float MortarWindup = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float MortarCooldown = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Mortar", meta = (EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	TSubclassOf<UDamageType> MortarDamageType;

	// 스프링클러: 몸을 중심으로 여러 줄기의 탄을 회전시키며 뿌린다 (탄은 ProjectileClass, 데미지 타입은 AttackDamageType)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerWindup = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerDuration = 1.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "0.02", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerFireInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "1",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	int32 SprinklerStreams = 3;

	// 회전 속도 (도/초)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (Units = "deg",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerTurnRate = 120.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "0",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerDamage = 6.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "0", Units = "cm/s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerSpeed = 620.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Sprinkler", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float SprinklerCooldown = 6.f;

	// 일자 레이저: 기를 모으는 동안 바닥에 선이 표시되고(방향 고정), 다 차면 그 선 위를 한 번에 태운다
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Laser", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float LaserWindup = 0.9f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Laser", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float LaserLength = 1900.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Laser", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float LaserHalfWidth = 45.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Laser", meta = (ClampMin = "0",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float LaserDamage = 22.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Laser", meta = (ClampMin = "0", Units = "s",
		EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	float LaserCooldown = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attack|Artillery|Laser", meta = (EditCondition = "AttackType == EEnemyAttackType::Artillery"))
	TSubclassOf<UDamageType> LaserDamageType;
};
