#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShotgunPellet.generated.h"

class AShotgunBlast;
class UDamageType;
class UProjectileMovementComponent;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

/**
 * 플레이어 산탄 한 발. 히트스캔 대신 실제로 날아가는 탄피 모양 투사체다.
 *
 * - 충돌: Pawn과 Overlap(맞으면 데미지 후 사라짐), WorldStatic(벽)과 Block. 적 탄(AProjectile)과 같은 이유로
 *   WorldDynamic은 무시한다. 탄끼리 부딪히지 않게 하고, 템플릿 바닥(WorldDynamic)에도 걸리지 않게 하기 위해서다.
 * - 적에게 맞으면 그 지점에서 진행 방향 뒤쪽으로 부채꼴(피자 조각) 폭발 판정을 한다.
 *   맞은 적 뒤에 몰려 있는 적까지 정리할 수 있게 해서, 산탄을 "몰려 있는 적에게 쓰는 기술"로 만든다.
 * - 직접 맞은 적은 폭발 대상에서 뺀다. 한 발로 두 번 맞지 않게 하기 위해서다.
 * - 수치(속도, 폭발 반경/각도/데미지)는 BP에서 조정한다. 탄 데미지와 사거리는 쏘는 쪽(APlayerCharacter)이 넣는다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AShotgunPellet : public AActor
{
	GENERATED_BODY()

public:
	AShotgunPellet();

	// SpawnActorDeferred 직후, FinishSpawning 전에 호출한다. 사거리 = 속도 × 수명.
	void InitPellet(float InDamage, TSubclassOf<UDamageType> InDamageType, const FVector& InDirection, float InRange);

	float GetSpeed() const { return Speed; }
	FVector GetFlightVelocity() const { return Direction * Speed; }
	float GetBlastRadius() const { return BlastRadius; }
	float GetBlastHalfAngle() const { return BlastHalfAngle; }
	float GetBlastDamage() const { return BlastDamage; }

	/**
	 * 폭발 판정: Apex에서 Direction 쪽으로 반지름 Radius, 반각 HalfAngleDeg의 부채꼴 안에 있는 대상을 고른다.
	 * 캡슐 반지름만큼 여유를 줘서 몸 일부만 걸쳐도 맞게 한다. 테스트에서도 쓰려고 static으로 뺐다.
	 */
	static bool IsInBlastSector(const FVector& Apex, const FVector& Direction, float Radius, float HalfAngleDeg,
		const FVector& TargetLocation, float TargetRadius);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	// 탄피 모양 메시 (BP에서 메시/머티리얼 지정)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> Movement;

	// 날아가는 속도 (cm/s). 너무 느리면 산탄 느낌이 없고, 너무 빠르면 탄이 보이지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "Pellet", meta = (ClampMin = "100", Units = "cm/s"))
	float Speed = 4000.f;

	// 부채꼴 폭발의 반지름 (맞은 지점부터)
	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0", Units = "cm"))
	float BlastRadius = 350.f;

	// 부채꼴의 반각. 30이면 진행 방향 기준 좌우 30도씩, 합쳐서 60도 조각
	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float BlastHalfAngle = 30.f;

	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0"))
	float BlastDamage = 8.f;

	// 폭발 시각 효과
	UPROPERTY(EditDefaultsOnly, Category = "Blast")
	TSubclassOf<AShotgunBlast> BlastClass;

	UPROPERTY(EditDefaultsOnly, Category = "Blast")
	TObjectPtr<USoundBase> BlastSound;

private:
	UFUNCTION()
	void OnCollisionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnProjectileStopped(const FHitResult& ImpactResult);

	// 맞을 수 있는 대상인지: 쏜 사람이 아니고, 플레이어가 조종하지 않으며, 살아 있는 HealthComponent가 있다.
	bool IsValidTarget(const AActor* Other) const;

	void Explode(const FVector& Apex, AActor* DirectHit);

	float Damage = 0.f;
	TSubclassOf<UDamageType> DamageType;
	FVector Direction = FVector::ForwardVector;
	bool bHasHit = false;
};
