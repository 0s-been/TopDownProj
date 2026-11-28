#include "Enemy/EnemyBase.h"

#include "TopDownUEProj.h"

#include "Combat/HealthComponent.h"
#include "Combat/Projectile.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyData.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AEnemyBase::AEnemyBase()
{
	AIControllerClass = AEnemyAIController::StaticClass();
	// 레벨에 배치한 적과 GameMode가 스폰한 적 모두 자동으로 AI가 붙게 한다.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// 회전: AI가 플레이어에게 포커스를 두면 컨트롤러의 목표 회전이 플레이어 쪽이 된다.
	// bUseControllerRotationYaw로 즉시 돌리지 않고, CharacterMovement가 RotationRate 속도로 돌게 한다.
	// 그래야 뒤로 돌아갈 때 뚝 끊기지 않는다.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
}

void AEnemyBase::BeginPlay()
{
	// Super에서 컴포넌트 BeginPlay가 먼저 실행되므로(HealthComponent가 HP를 기본값으로 채움),
	// 그 뒤에 데이터를 덮어쓴다.
	Super::BeginPlay();

	if (EnemyData)
	{
		HealthComponent->InitializeHealth(EnemyData->MaxHealth);
		GetCharacterMovement()->MaxWalkSpeed = EnemyData->MoveSpeed;
	}
	else
	{
		UE_LOG(LogTopDown, Warning, TEXT("%s: EnemyData가 지정되지 않았습니다."), *GetName());
	}
}

float AEnemyBase::GetAttackRange() const
{
	return EnemyData ? EnemyData->AttackRange : 0.f;
}

bool AEnemyBase::CanStartAttack() const
{
	const UWorld* World = GetWorld();
	return EnemyData && World && !HealthComponent->IsDead() && !bAttackPending && World->GetTimeSeconds() >= AttackReadyTime;
}

void AEnemyBase::StartAttack(AActor* Target)
{
	if (!CanStartAttack() || !Target)
	{
		return;
	}

	AttackTarget = Target;
	bAttackPending = true;
	AttackHitTime = GetWorld()->GetTimeSeconds() + EnemyData->AttackWindup;

	ReceiveAttackWindup();

	// 준비 시간이 0이면 바로 실행한다.
	UpdateAttack();
}

void AEnemyBase::UpdateAttack()
{
	if (!bAttackPending || GetWorld()->GetTimeSeconds() < AttackHitTime)
	{
		return;
	}

	bAttackPending = false;
	AttackReadyTime = GetWorld()->GetTimeSeconds() + EnemyData->AttackCooldown;

	switch (EnemyData->AttackType)
	{
	case EEnemyAttackType::Melee:
		PerformMeleeAttack();
		break;
	case EEnemyAttackType::Ranged:
		PerformRangedAttack();
		break;
	}

	ReceiveAttackPerformed();
}

void AEnemyBase::PerformMeleeAttack()
{
	// 판정은 준비 시간이 끝난 시점의 위치로 한다. 그 사이 플레이어가 대시로 빠져나가면 빗나간다.
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Center = GetActorLocation() + Forward * (EnemyData->AttackRange * 0.5f);

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyMelee), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(EnemyData->MeleeHitRadius), Params);

	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!IsPlayerTarget(Target) || Hit.Contains(Target))
		{
			continue;
		}
		Hit.Add(Target);

		const FVector Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const FHitResult HitResult(Target, Overlap.GetComponent(), Target->GetActorLocation(), -Direction);
		UGameplayStatics::ApplyPointDamage(Target, EnemyData->AttackDamage, Direction, HitResult, GetController(), this, EnemyData->AttackDamageType);
	}
}

void AEnemyBase::PerformRangedAttack()
{
	if (!EnemyData->ProjectileClass)
	{
		UE_LOG(LogTopDown, Warning, TEXT("%s: 원거리 적인데 ProjectileClass가 없습니다."), *GetName());
		return;
	}

	// 발사 시점의 플레이어 위치를 겨눈다(예측 사격 없음). 플레이어가 옆으로 움직이면 피할 수 있다.
	FVector Direction = GetActorForwardVector().GetSafeNormal2D();
	if (const AActor* Target = AttackTarget.Get())
	{
		const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			Direction = ToTarget;
		}
	}

	// 캡슐 바깥에서 생성해서 자기 몸에 바로 닿지 않게 한다.
	const FVector SpawnLocation = GetActorLocation() + Direction * (GetSimpleCollisionRadius() + 30.f);
	const FTransform SpawnTransform(Direction.Rotation(), SpawnLocation);

	// Deferred 스폰: 속도와 데미지를 먼저 넣은 뒤 BeginPlay가 실행되게 한다.
	AProjectile* Projectile = GetWorld()->SpawnActorDeferred<AProjectile>(EnemyData->ProjectileClass, SpawnTransform,
		this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile)
	{
		Projectile->InitProjectile(EnemyData->AttackDamage, EnemyData->AttackDamageType, Direction * EnemyData->ProjectileSpeed);
		Projectile->FinishSpawning(SpawnTransform);
	}
}

void AEnemyBase::HandleDeath(AController* Killer)
{
	// 준비 중이던 공격은 취소한다. 죽은 적이 공격하면 안 되기 때문이다.
	bAttackPending = false;
	AttackTarget.Reset();

	Super::HandleDeath(Killer);

	// AI를 떼어낸다. 컨트롤러가 더 이상 이 폰을 움직이거나 회전시키지 않는다.
	DetachFromControllerPendingDestroy();
	SetLifeSpan(CorpseLifeSpan);
}

bool AEnemyBase::IsPlayerTarget(const AActor* Actor)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return false;
	}
	const UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
	return Health && !Health->IsDead();
}
