#include "Enemy/EnemyBase.h"

#include "TopDownUEProj.h"

#include "Combat/AreaIndicator.h"
#include "Combat/HealthComponent.h"
#include "Combat/HitReactionComponent.h"
#include "Combat/MortarShell.h"
#include "Combat/Projectile.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyData.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/RootMotionSource.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// 돌진 RootMotionSource를 찾거나 지울 때 쓰는 이름
	const FName ChargeRootMotionName(TEXT("EnemyCharge"));
	// 내려찍기 충격 섬광이 사라지는 시간
	constexpr float ImpactFlashTime = 0.3f;
}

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
	if (!EnemyData)
	{
		return 0.f;
	}
	switch (EnemyData->AttackType)
	{
	case EEnemyAttackType::Brute:     return EnemyData->SlamTriggerRange;
	case EEnemyAttackType::Artillery: return EnemyData->ArtilleryRange;
	default:                          return EnemyData->AttackRange;
	}
}

float AEnemyBase::GetStopDistance() const
{
	if (!EnemyData)
	{
		return 0.f;
	}
	// 엘리트는 내려찍기 범위 안쪽까지 파고든다. 내려찍기가 쿨다운이면 몸으로 밀어붙이는 압박이 된다.
	return EnemyData->AttackType == EEnemyAttackType::Brute ? EnemyData->SlamTriggerRange * 0.6f : EnemyData->AttackRange;
}

bool AEnemyBase::ShouldFaceTarget() const
{
	// 방향이 정해진 공격(돌진, 레이저)은 준비하는 동안 몸을 돌리지 않는다. 바닥 예고와 실제 방향이 같아야 하기 때문이다.
	const bool bLockedDirection = (CurrentPattern == EEnemyAttackPattern::Charge || CurrentPattern == EEnemyAttackPattern::Laser)
		&& (bAttackPending || bCharging);
	return !bLockedDirection;
}

bool AEnemyBase::CanStartAttack() const
{
	const UWorld* World = GetWorld();
	return EnemyData && World && !HealthComponent->IsDead() && !bAttackPending && !bCharging && !bSprinkling
		&& World->GetTimeSeconds() >= AttackReadyTime;
}

EEnemyAttackPattern AEnemyBase::ChooseArtilleryPattern() const
{
	// 세 패턴을 돌아가며 쓴다: 다음 차례부터 쿨다운이 끝난 첫 패턴. 같은 패턴만 반복하지 않게 하기 위해서다.
	const double Now = GetWorld()->GetTimeSeconds();
	const EEnemyAttackPattern Order[] = { EEnemyAttackPattern::Mortar, EEnemyAttackPattern::Sprinkler, EEnemyAttackPattern::Laser };
	const double Ready[] = { MortarReadyTime, SprinklerReadyTime, LaserReadyTime };
	for (int32 Step = 0; Step < 3; ++Step)
	{
		const int32 Index = (ArtilleryCursor + Step) % 3;
		if (Now >= Ready[Index])
		{
			return Order[Index];
		}
	}
	return EEnemyAttackPattern::None;
}

EEnemyAttackPattern AEnemyBase::ChoosePattern(const AActor* Target) const
{
	if (!EnemyData || !Target)
	{
		return EEnemyAttackPattern::None;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float Distance = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation());

	if (EnemyData->AttackType == EEnemyAttackType::Artillery)
	{
		return Distance <= EnemyData->ArtilleryRange ? ChooseArtilleryPattern() : EEnemyAttackPattern::None;
	}
	if (EnemyData->AttackType != EEnemyAttackType::Brute)
	{
		return Distance <= EnemyData->AttackRange ? EEnemyAttackPattern::Basic : EEnemyAttackPattern::None;
	}

	// 엘리트: 붙어 있으면 내려찍기, 떨어져 있으면 돌진
	if (Distance <= EnemyData->SlamTriggerRange)
	{
		return Now >= SlamReadyTime ? EEnemyAttackPattern::Slam : EEnemyAttackPattern::None;
	}
	if (Distance <= EnemyData->ChargeTriggerRange && Now >= ChargeReadyTime)
	{
		return EEnemyAttackPattern::Charge;
	}
	return EEnemyAttackPattern::None;
}

bool AEnemyBase::TryStartAttack(AActor* Target)
{
	if (!CanStartAttack() || !Target)
	{
		return false;
	}
	const EEnemyAttackPattern Pattern = ChoosePattern(Target);
	if (Pattern == EEnemyAttackPattern::None)
	{
		return false;
	}
	BeginPattern(Target, Pattern);
	return true;
}

void AEnemyBase::StartAttack(AActor* Target)
{
	if (!CanStartAttack() || !Target)
	{
		return;
	}
	// 근거리/원거리 적은 거리와 상관없이 기본 공격을 시작한다(기존 동작).
	// 엘리트는 거리로 패턴을 고르고, 쓸 수 있는 패턴이 없으면 시작하지 않는다.
	EEnemyAttackPattern Pattern = EEnemyAttackPattern::Basic;
	if (EnemyData->AttackType == EEnemyAttackType::Brute || EnemyData->AttackType == EEnemyAttackType::Artillery)
	{
		Pattern = ChoosePattern(Target);
		if (Pattern == EEnemyAttackPattern::None)
		{
			return;
		}
	}
	BeginPattern(Target, Pattern);
}

float AEnemyBase::GetWindupFor(EEnemyAttackPattern Pattern) const
{
	switch (Pattern)
	{
	case EEnemyAttackPattern::Charge: return EnemyData->ChargeWindup;
	case EEnemyAttackPattern::Slam:   return EnemyData->SlamWindup;
	case EEnemyAttackPattern::Mortar:    return EnemyData->MortarWindup;
	case EEnemyAttackPattern::Sprinkler: return EnemyData->SprinklerWindup;
	case EEnemyAttackPattern::Laser:     return EnemyData->LaserWindup;
	default:                          return EnemyData->AttackWindup;
	}
}

float AEnemyBase::GetFeetZ() const
{
	return GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void AEnemyBase::BeginPattern(AActor* Target, EEnemyAttackPattern Pattern)
{
	AttackTarget = Target;
	CurrentPattern = Pattern;
	bAttackPending = true;
	const float Windup = GetWindupFor(Pattern);
	AttackHitTime = GetWorld()->GetTimeSeconds() + Windup;

	// 엘리트 패턴은 바닥에 범위를 미리 보여 준다. 판정과 같은 숫자를 쓴다.
	ClearTelegraph();
	if (Pattern == EEnemyAttackPattern::Charge)
	{
		// 방향은 기를 모으기 시작할 때 고정한다. 플레이어가 표시를 보고 옆으로 비킬 수 있게 하기 위해서다.
		ChargeDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (ChargeDirection.IsNearlyZero())
		{
			ChargeDirection = GetActorForwardVector().GetSafeNormal2D();
		}
		SetActorRotation(FRotator(0.f, ChargeDirection.Rotation().Yaw, 0.f));
		if (AAreaIndicator* Indicator = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
		{
			const float HalfWidth = GetCapsuleComponent()->GetScaledCapsuleRadius() + EnemyData->ChargeHitRadius;
			Indicator->ShowRect(GetActorLocation(), ChargeDirection, GetFeetZ(), EnemyData->ChargeDistance, HalfWidth,
				Windup, EAreaIndicatorMode::Telegraph, TelegraphColor);
			Telegraph = Indicator;
		}
	}
	else if (Pattern == EEnemyAttackPattern::Laser)
	{
		// 레이저도 방향을 준비 시작 때 고정한다. 바닥에 그 선을 미리 그려 옆으로 비킬 시간을 준다.
		LaserDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (LaserDirection.IsNearlyZero())
		{
			LaserDirection = GetActorForwardVector().GetSafeNormal2D();
		}
		SetActorRotation(FRotator(0.f, LaserDirection.Rotation().Yaw, 0.f));
		if (AAreaIndicator* Indicator = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
		{
			Indicator->ShowRect(GetActorLocation(), LaserDirection, GetFeetZ(), EnemyData->LaserLength, EnemyData->LaserHalfWidth,
				Windup, EAreaIndicatorMode::Telegraph, LaserColor);
			Telegraph = Indicator;
		}
	}
	else if (Pattern == EEnemyAttackPattern::Slam)
	{
		if (AAreaIndicator* Indicator = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
		{
			Indicator->ShowCircle(GetActorLocation(), GetFeetZ(), EnemyData->SlamRadius, Windup, EAreaIndicatorMode::Telegraph, TelegraphColor);
			Telegraph = Indicator;
		}
	}

	if (HitReaction)
	{
		HitReaction->SetGlow(WindupGlow);
	}
	if (WindupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WindupSound, GetActorLocation());
	}
	ReceiveAttackWindup();

	// 준비 시간이 0이면 바로 실행한다.
	UpdateAttack();
}

bool AEnemyBase::IsStaggered() const
{
	// 돌진 중에는 슈퍼아머: 맞아도 멈추지 않는다. 피하는 것이 정답인 공격이기 때문이다.
	return !bCharging && HitReaction && HitReaction->IsStaggered();
}

void AEnemyBase::CancelAttack()
{
	// 탄을 뿌리던 중이면 멈춘다 (경직으로 끊을 수 있다: 파고들어 때리는 것이 답인 패턴)
	if (bSprinkling)
	{
		EndSprinkler();
	}
	if (!bAttackPending)
	{
		return;
	}
	bAttackPending = false;
	CurrentPattern = EEnemyAttackPattern::None;
	AttackTarget.Reset();
	ClearTelegraph();
	if (HitReaction)
	{
		HitReaction->SetGlow(0.f);
	}
}

void AEnemyBase::ClearTelegraph()
{
	if (AAreaIndicator* Indicator = Telegraph.Get())
	{
		Indicator->Dismiss();
	}
	Telegraph.Reset();
}

void AEnemyBase::UpdateAttack()
{
	if (bCharging)
	{
		UpdateCharge();
		return;
	}
	if (bSprinkling)
	{
		UpdateSprinkler();
		return;
	}
	if (!bAttackPending || GetWorld()->GetTimeSeconds() < AttackHitTime)
	{
		return;
	}

	bAttackPending = false;
	ClearTelegraph();

	if (HitReaction)
	{
		HitReaction->SetGlow(0.f);
	}

	const double Now = GetWorld()->GetTimeSeconds();
	switch (CurrentPattern)
	{
	case EEnemyAttackPattern::Charge:
		// 돌진은 끝날 때 쿨다운을 건다 (EndCharge)
		BeginCharge();
		break;
	case EEnemyAttackPattern::Slam:
		AttackReadyTime = Now + EnemyData->AttackCooldown;
		SlamReadyTime = Now + EnemyData->SlamCooldown;
		PerformSlam();
		CurrentPattern = EEnemyAttackPattern::None;
		break;
	case EEnemyAttackPattern::Mortar:
		AttackReadyTime = Now + EnemyData->AttackCooldown;
		MortarReadyTime = Now + EnemyData->MortarCooldown;
		ArtilleryCursor = 1;
		PerformMortar();
		CurrentPattern = EEnemyAttackPattern::None;
		break;
	case EEnemyAttackPattern::Sprinkler:
		// 쿨다운은 다 뿌린 뒤에 건다 (EndSprinkler)
		ArtilleryCursor = 2;
		BeginSprinkler();
		break;
	case EEnemyAttackPattern::Laser:
		AttackReadyTime = Now + EnemyData->AttackCooldown;
		LaserReadyTime = Now + EnemyData->LaserCooldown;
		ArtilleryCursor = 0;
		PerformLaser();
		CurrentPattern = EEnemyAttackPattern::None;
		break;
	default:
		AttackReadyTime = Now + EnemyData->AttackCooldown;
		if (AttackSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, AttackSound, GetActorLocation());
		}
		if (EnemyData->AttackType == EEnemyAttackType::Ranged)
		{
			PerformRangedAttack();
		}
		else
		{
			PerformMeleeAttack();
		}
		CurrentPattern = EEnemyAttackPattern::None;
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

void AEnemyBase::PerformSlam()
{
	const FVector Center = GetActorLocation();

	// 원 판정: 대상 몸이 원에 걸치면 맞는다(대상 캡슐 반지름만큼 여유). 바닥 표시와 같은 반지름이다.
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemySlam), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(EnemyData->SlamRadius + 100.f), Params);

	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!IsPlayerTarget(Target) || Hit.Contains(Target))
		{
			continue;
		}
		const float Distance = FVector::Dist2D(Target->GetActorLocation(), Center);
		if (Distance > EnemyData->SlamRadius + Target->GetSimpleCollisionRadius())
		{
			continue;
		}
		Hit.Add(Target);
		// 바깥쪽으로 밀어낸다
		FVector Direction = (Target->GetActorLocation() - Center).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			Direction = GetActorForwardVector().GetSafeNormal2D();
		}
		const FHitResult HitResult(Target, Overlap.GetComponent(), Target->GetActorLocation(), -Direction);
		UGameplayStatics::ApplyPointDamage(Target, EnemyData->SlamDamage, Direction, HitResult, GetController(), this, EnemyData->SlamDamageType);
	}

	if (AAreaIndicator* Flash = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
	{
		Flash->ShowCircle(Center, GetFeetZ(), EnemyData->SlamRadius, ImpactFlashTime, EAreaIndicatorMode::Flash, ImpactColor);
	}
	if (SlamSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SlamSound, Center);
	}
}

void AEnemyBase::PerformMortar()
{
	const AActor* Target = AttackTarget.Get();
	if (!EnemyData->MortarShellClass || !Target)
	{
		return;
	}
	// 떨어질 자리: 첫 발은 대상의 발밑, 나머지는 그 주변 무작위. 조금씩 늦게 떨어져서 피할 리듬이 생긴다.
	const float TargetHalfHeight = Target->GetSimpleCollisionHalfHeight();
	const FVector TargetGround = Target->GetActorLocation() - FVector(0.f, 0.f, TargetHalfHeight);
	const FVector Muzzle = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	for (int32 i = 0; i < EnemyData->MortarShellCount; ++i)
	{
		FVector Landing = TargetGround;
		if (i > 0)
		{
			const float Angle = FMath::FRandRange(0.f, 2.f * PI);
			const float Radius = EnemyData->MortarSpread * FMath::Sqrt(FMath::FRand());
			Landing += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
		}
		const FTransform SpawnTransform(FRotator::ZeroRotator, Muzzle);
		if (AMortarShell* Shell = GetWorld()->SpawnActorDeferred<AMortarShell>(EnemyData->MortarShellClass, SpawnTransform, this, this,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Shell->FinishSpawning(SpawnTransform);
			Shell->Launch(Muzzle, Landing, EnemyData->MortarFlightTime + 0.15f * i, EnemyData->MortarRadius, EnemyData->MortarDamage,
				EnemyData->MortarDamageType, AreaIndicatorClass);
		}
	}
	if (MortarLaunchSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, MortarLaunchSound, GetActorLocation());
	}
}

void AEnemyBase::BeginSprinkler()
{
	bSprinkling = true;
	const double Now = GetWorld()->GetTimeSeconds();
	SprinkleEndTime = Now + EnemyData->SprinklerDuration;
	NextSprinkleTime = Now;
	// 첫 줄기는 대상 쪽으로 시작해서 돈다
	const AActor* Target = AttackTarget.Get();
	SprinkleAngle = Target ? (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw : GetActorRotation().Yaw;
	if (SprinklerSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SprinklerSound, GetActorLocation());
	}
	UpdateSprinkler();
}

void AEnemyBase::UpdateSprinkler()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Streams = FMath::Max(1, EnemyData->SprinklerStreams);
	while (bSprinkling && Now >= NextSprinkleTime && NextSprinkleTime < SprinkleEndTime)
	{
		if (EnemyData->ProjectileClass)
		{
			for (int32 s = 0; s < Streams; ++s)
			{
				const FVector Direction = FRotator(0.f, SprinkleAngle + 360.f * s / Streams, 0.f).Vector();
				const FVector SpawnLocation = GetActorLocation() + Direction * (GetSimpleCollisionRadius() + 30.f);
				const FTransform SpawnTransform(Direction.Rotation(), SpawnLocation);
				if (AProjectile* Projectile = GetWorld()->SpawnActorDeferred<AProjectile>(EnemyData->ProjectileClass, SpawnTransform,
					this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
				{
					Projectile->InitProjectile(EnemyData->SprinklerDamage, EnemyData->AttackDamageType, Direction * EnemyData->SprinklerSpeed);
					Projectile->FinishSpawning(SpawnTransform);
				}
			}
		}
		SprinkleAngle += EnemyData->SprinklerTurnRate * EnemyData->SprinklerFireInterval;
		NextSprinkleTime += EnemyData->SprinklerFireInterval;
	}
	if (bSprinkling && Now >= SprinkleEndTime)
	{
		EndSprinkler();
	}
}

void AEnemyBase::EndSprinkler()
{
	bSprinkling = false;
	CurrentPattern = EEnemyAttackPattern::None;
	const double Now = GetWorld()->GetTimeSeconds();
	AttackReadyTime = Now + EnemyData->AttackCooldown;
	SprinklerReadyTime = Now + EnemyData->SprinklerCooldown;
}

void AEnemyBase::PerformLaser()
{
	// 준비 때 고정한 선 위에 있으면 맞는다(몸이 걸치면 맞음). 플레이어만.
	const FVector Origin = GetActorLocation();
	if (AActor* Target = AttackTarget.Get(); Target && IsPlayerTarget(Target))
	{
		const FVector Offset = (Target->GetActorLocation() - Origin) * FVector(1.f, 1.f, 0.f);
		const float Along = FVector::DotProduct(Offset, LaserDirection);
		const float Side = FMath::Abs(FVector::DotProduct(Offset, FVector::CrossProduct(FVector::UpVector, LaserDirection)));
		const float Reach = EnemyData->LaserHalfWidth + Target->GetSimpleCollisionRadius();
		if (Along >= -Reach && Along <= EnemyData->LaserLength + Reach && Side <= Reach)
		{
			const FHitResult HitResult(Target, nullptr, Target->GetActorLocation(), -LaserDirection);
			UGameplayStatics::ApplyPointDamage(Target, EnemyData->LaserDamage, LaserDirection, HitResult, GetController(), this,
				EnemyData->LaserDamageType);
		}
	}
	// 연출: 선 전체가 밝게 타오르고(바깥 넓게 + 가운데 가늘게 한 번 더), 발사음
	if (AAreaIndicator* Beam = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
	{
		Beam->ShowRect(Origin, LaserDirection, GetFeetZ(), EnemyData->LaserLength, EnemyData->LaserHalfWidth, 0.35f,
			EAreaIndicatorMode::Flash, LaserColor);
	}
	if (AAreaIndicator* Core = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
	{
		Core->ShowRect(Origin, LaserDirection, GetFeetZ() + 2.f, EnemyData->LaserLength, EnemyData->LaserHalfWidth * 0.35f, 0.25f,
			EAreaIndicatorMode::Flash, FLinearColor(1.f, 0.85f, 0.95f));
	}
	if (LaserFireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, LaserFireSound, Origin);
	}
}

void AEnemyBase::BeginCharge()
{
	bCharging = true;
	bChargeHitDone = false;
	const float Duration = EnemyData->ChargeDistance / FMath::Max(1.f, EnemyData->ChargeSpeed);
	ChargeEndTime = GetWorld()->GetTimeSeconds() + Duration;

	// 플레이어 대시와 같은 방식: RootMotionSource로 정해진 시간 동안 속도를 덮어쓴다.
	// 벽에 막히면 CharacterMovement가 평소처럼 멈춰 세운다.
	TSharedPtr<FRootMotionSource_ConstantForce> Force = MakeShared<FRootMotionSource_ConstantForce>();
	Force->InstanceName = ChargeRootMotionName;
	Force->AccumulateMode = ERootMotionAccumulateMode::Override;
	Force->Priority = 5;
	Force->Force = ChargeDirection * EnemyData->ChargeSpeed;
	Force->Duration = Duration;
	Force->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Force->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
	GetCharacterMovement()->ApplyRootMotionSource(Force);

	if (ChargeSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ChargeSound, GetActorLocation());
	}
	// 출발하는 순간 바로 붙어 있는 대상도 맞을 수 있게 한 번 확인한다.
	UpdateCharge();
}

void AEnemyBase::UpdateCharge()
{
	// 경로 위의 플레이어에게 한 번만 데미지를 준다. 몸끼리 닿는 거리(두 캡슐 + 판정 여유)로 본다.
	if (!bChargeHitDone)
	{
		const AActor* Target = AttackTarget.Get();
		if (Target && IsPlayerTarget(Target))
		{
			const float ReachDistance = GetCapsuleComponent()->GetScaledCapsuleRadius() + EnemyData->ChargeHitRadius + Target->GetSimpleCollisionRadius();
			if (FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= ReachDistance)
			{
				bChargeHitDone = true;
				AActor* MutableTarget = AttackTarget.Get();
				const FHitResult HitResult(MutableTarget, nullptr, Target->GetActorLocation(), -ChargeDirection);
				UGameplayStatics::ApplyPointDamage(MutableTarget, EnemyData->ChargeDamage, ChargeDirection, HitResult, GetController(), this,
					EnemyData->ChargeDamageType);
			}
		}
	}

	if (GetWorld()->GetTimeSeconds() >= ChargeEndTime)
	{
		EndCharge();
	}
}

void AEnemyBase::EndCharge()
{
	if (!bCharging)
	{
		return;
	}
	bCharging = false;
	CurrentPattern = EEnemyAttackPattern::None;
	GetCharacterMovement()->RemoveRootMotionSource(ChargeRootMotionName);
	const double Now = GetWorld()->GetTimeSeconds();
	// 돌진 뒤에는 잠깐 숨을 고른다(AttackCooldown). 이때가 플레이어가 반격할 틈이다.
	AttackReadyTime = Now + EnemyData->AttackCooldown;
	ChargeReadyTime = Now + EnemyData->ChargeCooldown;
}

void AEnemyBase::HandleDeath(AController* Killer)
{
	// 준비 중이던 공격과 돌진을 멈춘다. 죽은 적이 공격하거나 시체가 미끄러지면 안 되기 때문이다.
	EndCharge();
	CancelAttack();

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
