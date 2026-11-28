#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DamageType.h"
#include "TopDownDamageType.generated.h"

class UCameraShakeBase;

/**
 * 공격 종류별 타격감 수치를 담는 DamageType.
 *
 * - 로직 없이 데이터만 둔다. 공격 종류마다 BP 서브클래스를 만든다
 *   (예: DT_Melee, DT_Shotgun, DT_EnemyProjectile).
 *   그래서 코드를 고치지 않고 에디터에서 타격감을 조정할 수 있다.
 * - UDamageType은 인스턴스를 만들지 않고 CDO로만 쓰인다.
 *   읽을 때는 GetDefault<UTopDownDamageType>(DamageTypeClass)를 쓴다.
 * - 이 수치는 HitReactionComponent가 읽는다. HealthComponent는 HP 규칙만 다루므로 이 클래스를 몰라도 된다.
 */
UCLASS(Blueprintable, BlueprintType)
class TOPDOWNUEPROJ_API UTopDownDamageType : public UDamageType
{
	GENERATED_BODY()

public:
	// 넉백 속도 (cm/s). LaunchCharacter에 XY 방향으로만 들어간다. 계획대로 "아주 약한" 넉백이 되도록 작게 둔다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction", meta = (ClampMin = "0", Units = "cm/s"))
	float KnockbackStrength = 250.f;

	// 경직 시간(초). 이 시간 동안 이동과 공격을 막는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction", meta = (ClampMin = "0", Units = "s"))
	float StaggerDuration = 0.2f;

	// 재생할 카메라 쉐이크 (Perlin Noise 패턴). 비워두면 쉐이크를 재생하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction")
	TSubclassOf<UCameraShakeBase> CameraShakeClass;

	/**
	 * 카메라 쉐이크 세기 배율.
	 * 플레이어의 공격(근접, 산탄)은 작게, 적의 공격은 조금 크게 둔다.
	 * 계획대로 "맞을 때가 때릴 때보다 조금 더 크게" 느껴지도록 하기 위해서다.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Reaction", meta = (ClampMin = "0"))
	float CameraShakeScale = 1.f;
};
