#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Projectile.generated.h"

class UDamageType;
class UProjectileMovementComponent;
class USphereComponent;

/**
 * 원거리 적의 탄. 플레이어가 보고 피할 수 있어야 하므로 히트스캔이 아니라 실제로 날아가는 액터로 만든다.
 *
 * - 충돌: Pawn과는 Overlap(맞으면 데미지 후 사라짐), WorldStatic과는 Block(벽에 닿으면 사라짐).
 *   Pawn과 Block으로 하면 탄이 적 몸에 막혀 멈추므로 Overlap을 쓴다.
 * - 데미지는 플레이어가 조종하는 폰에만 준다. 다른 적의 몸은 그냥 통과한다.
 * - 속도, 데미지, DamageType은 쏘는 쪽(AEnemyBase)이 InitProjectile로 넣는다. 수치가 EnemyData 한 곳에 모이게 하기 위해서다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AProjectile : public AActor
{
	GENERATED_BODY()

public:
	AProjectile();

	// SpawnActorDeferred 직후, FinishSpawning 전에 호출한다.
	void InitProjectile(float InDamage, TSubclassOf<UDamageType> InDamageType, const FVector& InVelocity);

	/**
	 * Other에게 데미지를 줄 수 있으면 주고 탄을 파괴한다.
	 * @return 데미지를 줬으면 true. 대상이 아니면(쏜 적 자신, 다른 적 등) false이고 탄은 계속 날아간다.
	 */
	bool TryDamage(AActor* Other, const FHitResult& Hit);

	float GetDamage() const { return Damage; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> Movement;

	// 맞았을 때(플레이어 또는 벽) 이펙트/사운드를 BP에서 붙이는 이벤트. 이 직후 탄이 파괴된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Projectile", meta = (DisplayName = "On Impact"))
	void ReceiveImpact(const FHitResult& Hit);

private:
	UFUNCTION()
	void OnCollisionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	// 벽 등 Block 대상에 막혀 ProjectileMovement가 멈췄을 때
	UFUNCTION()
	void OnProjectileStopped(const FHitResult& ImpactResult);

	float Damage = 0.f;
	TSubclassOf<UDamageType> DamageType;
};
