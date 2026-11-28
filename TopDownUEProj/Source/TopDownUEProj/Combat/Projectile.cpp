#include "Combat/Projectile.h"

#include "Combat/HealthComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"

AProjectile::AProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	// 아무것에도 닿지 않고 아레나 밖으로 나간 탄이 계속 남지 않게 한다.
	InitialLifeSpan = 4.f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(15.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	// WorldStatic(벽)에만 막힌다. WorldDynamic은 막지 않는다: 탄 자신이 WorldDynamic이라,
	// 막게 하면 탄끼리 서로 Block해서 원거리 적 여러 마리의 탄이 공중에서 부딪혀 사라진다.
	// 그래서 아레나 벽은 Static(WorldStatic)으로 둔다.
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->InitialSpeed = 900.f;
	Movement->MaxSpeed = 0.f; // 0 = 제한 없음. 속도는 InitProjectile에서 정한다.
	// InitProjectile은 월드 기준 속도를 넣는다. 기본값(true)이면 엔진이 초기화할 때 이 속도를
	// 탄의 로컬 기준으로 다시 회전시킨다. 탄이 이미 진행 방향을 보고 생성되므로 회전이 두 번 들어가
	// 엉뚱한 방향으로 날아간다. (자동화 테스트 TopDown.Enemy.RangedProjectile이 잡은 버그)
	Movement->bInitialVelocityInLocalSpace = false;

	Collision->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnCollisionOverlap);
	// 벽에 막혔을 때는 OnComponentHit 대신 이동 컴포넌트의 정지 이벤트를 쓴다.
	// "이동이 막혀 멈췄다"는 의미가 정확히 이것이고, 피직스 충돌 알림 설정과도 상관없다.
	Movement->OnProjectileStop.AddDynamic(this, &ThisClass::OnProjectileStopped);
}

void AProjectile::InitProjectile(float InDamage, TSubclassOf<UDamageType> InDamageType, const FVector& InVelocity)
{
	Damage = InDamage;
	DamageType = InDamageType;
	// InitialSpeed 대신 Velocity를 직접 넣는다. 방향과 속도를 쏘는 쪽에서 한 번에 정하기 위해서다.
	Movement->Velocity = InVelocity;
	Movement->InitialSpeed = InVelocity.Size();
}

bool AProjectile::TryDamage(AActor* Other, const FHitResult& Hit)
{
	// 쏜 적 자신, 다른 적, 이미 죽은 대상은 무시하고 통과한다.
	const APawn* Pawn = Cast<APawn>(Other);
	if (!Pawn || Pawn == GetInstigator() || !Pawn->IsPlayerControlled())
	{
		return false;
	}
	const UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
	if (!Health || Health->IsDead())
	{
		return false;
	}

	const FVector Direction = Movement->Velocity.GetSafeNormal2D();
	UGameplayStatics::ApplyPointDamage(Other, Damage, Direction, Hit, GetInstigatorController(), this, DamageType);

	ReceiveImpact(Hit);
	Destroy();
	return true;
}

void AProjectile::OnCollisionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// 스윕 이동 중 겹친 경우 SweepResult에 맞은 위치가 들어 있다. 아니면 탄 위치를 쓴다.
	const FHitResult Hit = bFromSweep ? SweepResult : FHitResult(OtherActor, OtherComp, GetActorLocation(), -GetActorForwardVector());
	TryDamage(OtherActor, Hit);
}

void AProjectile::OnProjectileStopped(const FHitResult& ImpactResult)
{
	// 벽이나 바닥에 막혔다.
	ReceiveImpact(ImpactResult);
	Destroy();
}
