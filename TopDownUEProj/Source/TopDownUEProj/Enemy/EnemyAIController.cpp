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

	// 경직 중: 준비 중이던 공격을 끊고, 움직이지도 돌지도 않는다.
	if (Enemy->IsStaggered())
	{
		Enemy->CancelAttack();
		ClearFocus(EAIFocusPriority::Gameplay);
		State = EEnemyAIState::Idle;
		return State;
	}

	// 대상을 바라본다. 실제 회전은 CharacterMovement가 RotationRate 속도로 따라간다.
	// 엘리트의 돌진은 방향이 고정이라, 기를 모으고 달리는 동안에는 돌지 않는다.
	if (Enemy->ShouldFaceTarget())
	{
		SetFocus(Target);
	}
	else
	{
		ClearFocus(EAIFocusPriority::Gameplay);
	}

	// 준비 중인 공격이 있으면 판정 시각을 확인한다(돌진 중이면 돌진을 진행한다). 공격 중에는 걷지 않는다.
	Enemy->UpdateAttack();
	if (Enemy->IsAttacking())
	{
		State = EEnemyAIState::Attack;
		return State;
	}

	// 쓸 수 있는 공격이 있으면 시작한다. 어떤 공격을 쓸지(거리, 패턴별 쿨다운)는 적이 고른다.
	if (Enemy->TryStartAttack(Target))
	{
		State = EEnemyAIState::Attack;
		return State;
	}

	const FVector ToTarget = (Target->GetActorLocation() - Enemy->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	if (ToTarget.Size() <= Enemy->GetStopDistance())
	{
		// 충분히 가까움: 멈춰서 쿨다운이 끝나기를 기다린다.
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
