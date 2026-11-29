#include "Combat/ShotgunPellet.h"

#include "Combat/HealthComponent.h"
#include "Combat/ShotgunBlast.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TopDownUEProj.h"

namespace
{
	// 마지막으로 폭발음을 낸 월드 시각. 레벨을 다시 열면 시간이 0부터 다시 시작하므로 차이의 절댓값으로 비교한다.
	// (그냥 빼면 차이가 음수가 되어, 이전 판의 시각에 도달할 때까지 소리가 막힌다)
	double LastBlastSoundTime = -1.0;
}

AShotgunPellet::AShotgunPellet()
{
	PrimaryActorTick.bCanEverTick = false;
	InitialLifeSpan = 1.f; // InitPellet에서 사거리에 맞춰 다시 정한다

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(10.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetCanEverAffectNavigation(false);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->MaxSpeed = 0.f;
	// 월드 기준 속도를 넣으므로 로컬 회전을 다시 적용하지 않는다 (AProjectile과 같은 이유)
	Movement->bInitialVelocityInLocalSpace = false;

	Collision->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnCollisionOverlap);
	Movement->OnProjectileStop.AddDynamic(this, &ThisClass::OnProjectileStopped);
}

void AShotgunPellet::InitPellet(float InDamage, TSubclassOf<UDamageType> InDamageType, const FVector& InDirection, float InRange)
{
	Damage = InDamage;
	DamageType = InDamageType;
	Direction = InDirection.GetSafeNormal2D();
	Movement->Velocity = Direction * Speed;
	Movement->InitialSpeed = Speed;
	// 사거리 끝에서 사라진다. 속도가 일정하므로 수명으로 사거리를 정하는 것이 가장 단순하다.
	// FinishSpawning 전에 불리므로 InitialLifeSpan을 바꾼다. AActor::BeginPlay가 InitialLifeSpan으로 수명을 다시 정하기 때문이다.
	InitialLifeSpan = FMath::Max(0.05f, InRange / Speed);
	SetLifeSpan(InitialLifeSpan);
}

bool AShotgunPellet::IsValidTarget(const AActor* Other) const
{
	const APawn* Pawn = Cast<APawn>(Other);
	if (!Pawn || Pawn == GetInstigator() || Pawn->IsPlayerControlled())
	{
		return false;
	}
	const UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
	return Health && !Health->IsDead();
}

bool AShotgunPellet::IsInBlastSector(const FVector& Apex, const FVector& InDirection, float Radius, float HalfAngleDeg,
	const FVector& TargetLocation, float TargetRadius)
{
	const FVector ToTarget = (TargetLocation - Apex) * FVector(1, 1, 0);
	const float Distance = ToTarget.Size();
	if (Distance > Radius + TargetRadius)
	{
		return false;
	}
	if (Distance <= KINDA_SMALL_NUMBER)
	{
		return true;
	}
	// 각도 판정에도 몸 크기만큼 여유를 준다: 중심이 부채꼴 밖이어도 몸이 걸치면 맞는다.
	const float AngleToTarget = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(ToTarget / Distance, InDirection.GetSafeNormal2D())));
	const float AngleSlack = FMath::RadiansToDegrees(FMath::Atan2(TargetRadius, Distance));
	return AngleToTarget <= HalfAngleDeg + AngleSlack;
}

void AShotgunPellet::OnCollisionOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bHasHit || !IsValidTarget(OtherActor))
	{
		return;
	}
	bHasHit = true;

	FHitResult Hit = bFromSweep ? SweepResult : FHitResult(OtherActor, OtherComp, GetActorLocation(), -Direction);
	if (Hit.ImpactPoint.IsZero())
	{
		Hit.ImpactPoint = GetActorLocation();
	}
	UGameplayStatics::ApplyPointDamage(OtherActor, Damage, Direction, Hit, GetInstigatorController(), this, DamageType);

	Explode(Hit.ImpactPoint, OtherActor);
	Destroy();
}

void AShotgunPellet::OnProjectileStopped(const FHitResult& ImpactResult)
{
	// 벽에 막혔다. 폭발은 적에게 맞았을 때만 한다.
	Destroy();
}

void AShotgunPellet::Explode(const FVector& Apex, AActor* DirectHit)
{
	UWorld* World = GetWorld();

	if (BlastDamage > 0.f && BlastRadius > 0.f)
	{
		// 넓게 구로 모은 뒤 부채꼴로 거른다. 엔진에 부채꼴 쿼리가 없기 때문이다.
		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShotgunBlast), false, this);
		Params.AddIgnoredActor(DirectHit);
		if (AActor* Shooter = GetInstigator())
		{
			Params.AddIgnoredActor(Shooter);
		}
		World->OverlapMultiByObjectType(Overlaps, Apex, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeSphere(BlastRadius + 100.f), Params);

		TSet<AActor*> Damaged;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Target = Overlap.GetActor();
			if (!Target || Damaged.Contains(Target) || !IsValidTarget(Target))
			{
				continue;
			}
			float TargetRadius = 0.f;
			if (const APawn* Pawn = Cast<APawn>(Target))
			{
				if (const UCapsuleComponent* Capsule = Pawn->FindComponentByClass<UCapsuleComponent>())
				{
					TargetRadius = Capsule->GetScaledCapsuleRadius();
				}
			}
			if (!IsInBlastSector(Apex, Direction, BlastRadius, BlastHalfAngle, Target->GetActorLocation(), TargetRadius))
			{
				continue;
			}
			Damaged.Add(Target);
			const FHitResult Hit(Target, nullptr, Target->GetActorLocation(), -Direction);
			UGameplayStatics::ApplyPointDamage(Target, BlastDamage, Direction, Hit, GetInstigatorController(), this, DamageType);
		}
		UE_LOG(LogTopDown, Verbose, TEXT("산탄 폭발: %d명"), Damaged.Num());
	}

	if (BlastClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AShotgunBlast* Blast = World->SpawnActor<AShotgunBlast>(BlastClass, Apex, Direction.Rotation(), SpawnParams))
		{
			Blast->Init(Apex, Direction, BlastRadius, BlastHalfAngle);
		}
	}
	// 폭발음은 같은 순간(0.05초 안)에 한 번만 낸다. 한 발사에서 여러 발이 동시에 맞으면 같은 소리가 겹쳐
	// 귀가 아플 만큼 커지기 때문이다. 시각 효과는 맞은 자리마다 따로 보여 준다.
	if (BlastSound && FMath::Abs(World->GetTimeSeconds() - LastBlastSoundTime) > 0.05)
	{
		LastBlastSoundTime = World->GetTimeSeconds();
		UGameplayStatics::PlaySoundAtLocation(this, BlastSound, Apex);
	}
}
