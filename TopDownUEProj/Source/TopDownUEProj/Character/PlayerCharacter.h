#pragma once

#include "CoreMinimal.h"
#include "Character/TopDownCharacterBase.h"
#include "PlayerCharacter.generated.h"

class UCameraComponent;
class UCurveFloat;
class UDamageType;
class USpringArmComponent;

/**
 * 플레이어 캐릭터: 몸과 행동(이동, 조준 회전, 근접 공격, 산탄, 대시).
 *
 * - 입력은 직접 받지 않는다. ATopDownPlayerController가 입력을 해석해서 이 클래스의 함수를 호출한다.
 *   역할 분담: "무엇을 눌렀는가"는 컨트롤러, "무엇을 하는가"는 캐릭터.
 * - 수치는 EditDefaultsOnly로 노출해서 BP_PlayerCharacter에서 조정한다.
 *   플레이어는 한 종류뿐이라 DataAsset으로 따로 빼도 재사용할 곳이 없다.
 *   그래서 BP 기본값을 데이터로 쓴다. 적은 두 종류가 같은 클래스를 쓰므로 3단계에서 DataAsset을 쓴다.
 * - 이펙트와 사운드는 BP 이벤트(On Melee Attack, On Shotgun Fired, On Dash)에서 붙인다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API APlayerCharacter : public ATopDownCharacterBase
{
	GENERATED_BODY()

public:
	APlayerCharacter();

	// 월드 좌표를 바라보도록 Yaw만 회전한다. 컨트롤러가 매 프레임 커서 위치로 호출한다.
	void AimAt(const FVector& WorldTarget);

	// 월드 기준 방향으로 이동 입력을 넣는다. Z 성분은 무시된다.
	void Move(const FVector& WorldDirection, float Scale);

	// 전방 반타원 범위 근접 공격 (긴 축 = 바라보는 방향)
	void MeleeAttack();

	// 부채꼴 산탄 (히트스캔 라인 트레이스 N발)
	void FireShotgun();

	// 이동 입력 방향으로 짧게 대시한다. 입력이 없으면 바라보는 방향으로 대시한다.
	void Dash();

	UFUNCTION(BlueprintPure, Category = "Dash")
	bool IsDashing() const;

	/**
	 * 행동(이동, 공격, 대시)을 할 수 있는 상태인지 여부.
	 * 지금은 사망 여부만 확인한다. 타격감 작업 때 경직 상태를 여기에 추가한다.
	 */
	virtual bool CanAct() const;

protected:
	virtual void HandleDeath(AController* Killer) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Attack", meta = (DisplayName = "On Melee Attack"))
	void ReceiveMeleeAttack(int32 HitCount);

	// PelletEnds: 각 탄의 끝점(맞은 곳 또는 사거리 끝). Niagara 탄 궤적 연출에 쓴다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Attack", meta = (DisplayName = "On Shotgun Fired"))
	void ReceiveShotgunFired(const TArray<FVector>& PelletEnds);

	UFUNCTION(BlueprintImplementableEvent, Category = "Dash", meta = (DisplayName = "On Dash"))
	void ReceiveDash(FVector Direction);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> TopDownCamera;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0"))
	float MeleeDamage = 20.f;

	/**
	 * 판정은 전방 반타원이다. 긴 축은 바라보는 방향(= 클릭한 커서 방향), 짧은 축은 좌우다.
	 * 앞으로는 멀리 닿고 옆으로는 좁게 닿게 해서, 조준한 쪽으로 공격이 뻗는 느낌을 준다.
	 */
	// 앞 방향 반지름 (cm). 타원의 긴 반지름.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "cm"))
	float MeleeForwardRadius = 400.f;

	// 좌우 방향 반지름 (cm). 타원의 짧은 반지름.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "cm"))
	float MeleeSideRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "s"))
	float MeleeCooldown = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee")
	TSubclassOf<UDamageType> MeleeDamageType;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "1"))
	int32 PelletCount = 7;

	// 한 발당 데미지. 여러 발이 같은 적에 맞으면 데미지는 발마다 들어간다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0"))
	float PelletDamage = 6.f;

	// 부채꼴 전체 각도 (도)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float ShotgunSpreadAngle = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", Units = "cm"))
	float ShotgunRange = 1000.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", Units = "s"))
	float ShotgunCooldown = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun")
	TSubclassOf<UDamageType> ShotgunDamageType;

	/**
	 * 대시 총 이동 거리 (cm). 최고 속도는 이 거리와 속도 곡선에서 자동으로 계산한다.
	 * 곡선 모양을 바꿔도 거리가 그대로 유지되도록, 속도 대신 거리를 입력값으로 둔다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Dash", meta = (ClampMin = "0", Units = "cm"))
	float DashDistance = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Dash", meta = (ClampMin = "0.01", Units = "s"))
	float DashDuration = 0.25f;

	/**
	 * 대시 속도 곡선. X = 대시 진행도(0~1), Y = 최고 속도 대비 비율(0~1).
	 * 비워두면 기본 곡선을 쓴다: 출발부터 높은 속도로 튀어나가서(급가속) 짧게 최고 속도를 유지하고,
	 * 뒤쪽에서 빠르게 멈춘다(급감속). 등속 대시보다 "튀어나갔다 박히는" 느낌이 난다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Dash")
	TObjectPtr<UCurveFloat> DashSpeedCurve;

	UPROPERTY(EditDefaultsOnly, Category = "Dash", meta = (ClampMin = "0", Units = "s"))
	float DashCooldown = 0.6f;

	// 공격 판정 범위와 탄 궤적을 화면에 그린다. 이펙트가 없는 동안 판정을 눈으로 확인하는 용도다. Shipping에서는 동작하지 않는다.
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDrawDebugAttacks = false;

private:
	// 대상에 데미지를 줄 수 있는지 (HealthComponent가 있고 살아 있는지)
	static bool IsDamageableTarget(const AActor* Target);

	// 현재 월드 시간이 쿨다운 끝 시간을 지났는지 확인하고, 지났으면 다음 쿨다운 끝 시간을 기록한다.
	bool TryConsumeCooldown(double& InOutReadyTime, float Cooldown) const;

	// 쿨다운이 끝나는 월드 시간. 무적 시간과 같은 이유로 타이머 대신 시간을 기록한다.
	double MeleeReadyTime = 0.0;
	double ShotgunReadyTime = 0.0;
	double DashReadyTime = 0.0;

	// 대시가 끝나는 월드 시간
	double DashEndTime = 0.0;

	// DashSpeedCurve가 비어 있을 때 쓰는 기본 곡선. 런타임에 만들고 GC가 지우지 않도록 UPROPERTY로 잡는다.
	// (RootMotionSource는 TSharedPtr로 관리되는 구조체라서 그 안의 곡선 참조만으로는 GC 추적이 보장되지 않는다)
	UPROPERTY(Transient)
	TObjectPtr<UCurveFloat> DefaultDashSpeedCurve;

	// 실제로 쓸 곡선 (DashSpeedCurve 또는 기본 곡선)
	UCurveFloat* GetDashCurve();

	// 곡선 아래 넓이(0~1 구간 평균 속도 비율). 최고 속도 = 거리 / (시간 x 넓이)
	static float ComputeCurveArea(const UCurveFloat* Curve);
};
