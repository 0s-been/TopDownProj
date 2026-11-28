#include "Enemy/EnemyAIController.h"

#include "Combat/HealthComponent.h"
#include "Enemy/EnemyBase.h"
#include "Game/TopDownGameState.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AEnemyAIController::AEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AEnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TickBehavior();
}

EEnemyAIState AEnemyAIController::TickBehavior()
{
	AEnemyBase* Enemy = Cast<AEnemyBase>(GetPawn());
	const UHealthComponent* SelfHealth = Enemy ? Enemy->GetHealthComponent() : nullptr;
	const ATopDownGameState* GameState = GetWorld()->GetGameState<ATopDownGameState>();
	APawn* Target = FindTarget();
	const UHealthComponent* TargetHealth = Target ? Target->FindComponentByClass<UHealthComponent>() : nullptr;

	const bool bCanAct = Enemy && SelfHealth && !SelfHealth->IsDead();
	const bool bHasTarget = Target && TargetHealth && !TargetHealth->IsDead();
	const bool bGameOver = GameState && GameState->IsGameOver();

	if (!bCanAct || !bHasTarget || bGameOver)
	{
		ClearFocus(EAIFocusPriority::Gameplay);
		State = EEnemyAIState::Idle;
		return State;
	}

	// 항상 대상을 바라본다. 실제 회전은 CharacterMovement가 RotationRate 속도로 따라간다.
	SetFocus(Target);

	// 준비 중인 공격이 있으면 판정 시각을 확인한다. 공격 중에는 움직이지 않는다.
	Enemy->UpdateAttack();
	if (Enemy->IsAttacking())
	{
		State = EEnemyAIState::Attack;
		return State;
	}

	const FVector ToTarget = (Target->GetActorLocation() - Enemy->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	if (ToTarget.Size() <= Enemy->GetAttackRange())
	{
		// 사거리 안: 멈춘다. 쿨다운이 끝났으면 공격을 시작한다.
		if (Enemy->CanStartAttack())
		{
			Enemy->StartAttack(Target);
		}
		State = EEnemyAIState::Attack;
		return State;
	}

	// 사거리 밖: 대상 방향으로 직진한다.
	Enemy->AddMovementInput(ToTarget.GetSafeNormal(), 1.f);
	State = EEnemyAIState::Chase;
	return State;
}

APawn* AEnemyAIController::FindTarget() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}
