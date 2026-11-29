// 적, AI, 탄, 스폰 자동화 테스트. 실행 방법과 테스트 월드의 주의점은 Docs/TechnicalDesign.md "자동화 테스트" 절 참고.
//
// AI 판단은 AEnemyAIController::TickBehavior를 직접 호출해서 검증한다.
// 이 테스트 월드에서는 CharacterMovement 이동이 첫 프레임 이후 돌지 않으므로(2단계에서 확인),
// "실제로 걸어가는 거리" 대신 "어느 방향으로 이동 입력을 넣었는가"를 본다.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerCharacter.h"
#include "Combat/Projectile.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyBase.h"
#include "Enemy/EnemyData.h"
#include "EngineUtils.h"
#include "Game/TopDownGameMode.h"
#include "Game/TopDownGameState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/ProjectileMovementComponent.h"

#include "Tests/TopDownTestHelpers.h"

using namespace TopDownTests;

namespace TopDownEnemyTests
{
	// 플레이어를 스폰하고 PlayerController로 빙의시킨다.
	// 적은 "플레이어가 조종하는 폰"만 공격하므로 컨트롤러가 꼭 있어야 한다.
	APlayerCharacter* SpawnPossessedPlayer(FScopedTestWorld& TW, const FVector& Location)
	{
		APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, Location);
		if (Player)
		{
			APlayerController* PC = TW.World->SpawnActor<APlayerController>();
			PC->Possess(Player);
		}
		return Player;
	}

	// 대상을 바라보는 회전. 이 테스트 월드에서는 CharacterMovement 회전이 돌지 않으므로 스폰할 때 미리 돌려 둔다.
	FRotator FacingRotation(const FVector& From, const FVector& To)
	{
		return (To - From).GetSafeNormal2D().Rotation();
	}

	AEnemyAIController* GetAI(AEnemyBase* Enemy)
	{
		return Enemy ? Cast<AEnemyAIController>(Enemy->GetController()) : nullptr;
	}
}

using namespace TopDownEnemyTests;

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownEnemyDataTest, "TopDown.Enemy.DataAndAutoPossess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownEnemyDataTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	for (const TCHAR* Path : { MeleeEnemyClassPath, RangedEnemyClassPath })
	{
		AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(Path, FVector(0, 0, TestZ));
		if (!TestNotNull(*FString::Printf(TEXT("%s 스폰"), Path), Enemy))
		{
			continue;
		}
		const UEnemyData* Data = Enemy->GetEnemyData();
		if (!TestNotNull(TEXT("EnemyData 지정"), Data))
		{
			continue;
		}
		TestEqual(TEXT("HP가 데이터의 MaxHealth"), GetHealth(Enemy), Data->MaxHealth);
		TestEqual(TEXT("이동 속도가 데이터의 MoveSpeed"), Enemy->GetCharacterMovement()->MaxWalkSpeed, Data->MoveSpeed);
		TestNotNull(TEXT("스폰하면 AI 컨트롤러가 자동으로 붙는다"), GetAI(Enemy));
		if (Data->AttackType == EEnemyAttackType::Ranged)
		{
			TestNotNull(TEXT("원거리 적은 탄 클래스가 있다"), Data->ProjectileClass.Get());
		}
		TestNotNull(TEXT("공격 DamageType 지정"), Data->AttackDamageType.Get());
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownEnemyMeleeAITest, "TopDown.Enemy.MeleeChaseWindupAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownEnemyMeleeAITest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	const FVector PlayerLocation(0, 0, TestZ);
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, PlayerLocation);
	const FVector FarLocation(600, 0, TestZ);
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FarLocation, FacingRotation(FarLocation, PlayerLocation));
	AEnemyAIController* AI = GetAI(Enemy);
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("근거리 적"), Enemy) || !TestNotNull(TEXT("AI"), AI))
	{
		return false;
	}
	const UEnemyData* Data = Enemy->GetEnemyData();

	// 1) 사거리 밖: 추적. 이동 입력이 플레이어 쪽(-X)을 향한다.
	TestEqual(TEXT("사거리 밖이면 추적"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Chase));
	const FVector Input = Enemy->GetPendingMovementInputVector().GetSafeNormal();
	TestTrue(TEXT("이동 입력이 플레이어 방향"), Input.Equals(FVector(-1, 0, 0), 0.01f));
	Enemy->ConsumeMovementInputVector();

	// 2) 사거리 안: 멈추고 공격 준비 시작. 이동 입력을 넣지 않는다.
	const FVector NearLocation(Data->AttackRange * 0.6f, 0, TestZ);
	Enemy->SetActorLocationAndRotation(NearLocation, FacingRotation(NearLocation, PlayerLocation));
	TestEqual(TEXT("사거리 안이면 공격 상태"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Attack));
	TestTrue(TEXT("공격 준비 중"), Enemy->IsAttacking());
	TestTrue(TEXT("공격 중에는 이동 입력 없음"), Enemy->GetPendingMovementInputVector().IsNearlyZero());
	TestEqual(TEXT("준비 시간 동안은 아직 안 맞는다"), GetHealth(Player), 100.f);

	// 3) 준비 시간이 지나면 판정
	TW.Advance(Data->AttackWindup + 0.05f);
	AI->TickBehavior();
	TestEqual(TEXT("준비 시간 뒤 플레이어가 맞는다"), GetHealth(Player), 100.f - Data->AttackDamage);
	TestFalse(TEXT("판정 후 공격 상태 해제"), Enemy->IsAttacking());

	// 4) 쿨다운 중에는 새 공격을 시작하지 않는다
	AI->TickBehavior();
	TestFalse(TEXT("쿨다운 중에는 다시 공격을 시작하지 않는다"), Enemy->IsAttacking());

	// 5) 피하기: 쿨다운이 끝난 뒤 공격 준비 중에 플레이어가 멀리 빠지면 빗나간다 (대시로 피하는 상황)
	TW.Advance(Data->AttackCooldown + 0.05f);
	Player->GetHealthComponent()->Heal(100.f);
	AI->TickBehavior();
	TestTrue(TEXT("쿨다운 뒤 다시 공격 준비"), Enemy->IsAttacking());
	Player->SetActorLocation(FVector(-600, 0, TestZ));
	TW.Advance(Data->AttackWindup + 0.05f);
	AI->TickBehavior();
	TestEqual(TEXT("준비 중에 빠져나가면 빗나간다"), GetHealth(Player), 100.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownEnemyRangedTest, "TopDown.Enemy.RangedProjectile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownEnemyRangedTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	const FVector PlayerLocation(0, 0, TestZ);
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, PlayerLocation);
	const FVector EnemyLocation(0, 500, TestZ);
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(RangedEnemyClassPath, EnemyLocation, FacingRotation(EnemyLocation, PlayerLocation));
	AEnemyBase* OtherEnemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(800, 800, TestZ));
	AEnemyAIController* AI = GetAI(Enemy);
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("원거리 적"), Enemy) || !TestNotNull(TEXT("AI"), AI))
	{
		return false;
	}
	const UEnemyData* Data = Enemy->GetEnemyData();
	TestTrue(TEXT("500cm는 원거리 적의 사거리 안"), Data->AttackRange >= 500.f);

	// 사거리 안이면 멈춰서 공격 준비 → 준비 시간 뒤 탄 발사
	TestEqual(TEXT("사거리 안이면 공격 상태"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Attack));
	TW.Advance(Data->AttackWindup + 0.05f);
	AI->TickBehavior();

	AProjectile* Projectile = nullptr;
	for (TActorIterator<AProjectile> It(TW.World); It; ++It)
	{
		Projectile = *It;
	}
	if (!TestNotNull(TEXT("준비 시간 뒤 탄이 생성된다"), Projectile))
	{
		return false;
	}

	const FVector Velocity = Projectile->FindComponentByClass<UProjectileMovementComponent>()->Velocity;
	TestTrue(TEXT("탄이 플레이어 쪽(-Y)으로 날아간다"), Velocity.GetSafeNormal().Equals(FVector(0, -1, 0), 0.01f));
	TestEqual(TEXT("탄 속도가 데이터의 ProjectileSpeed"), static_cast<float>(Velocity.Size()), Data->ProjectileSpeed, 1.f);
	TestEqual(TEXT("탄 데미지가 데이터의 AttackDamage"), Projectile->GetDamage(), Data->AttackDamage);
	TestTrue(TEXT("탄의 Instigator는 쏜 적"), Projectile->GetInstigator() == Enemy);

	// 충돌 처리: 쏜 적 자신과 다른 적은 통과하고, 플레이어만 맞는다
	const FHitResult Hit;
	TestFalse(TEXT("쏜 적 자신은 맞지 않는다"), Projectile->TryDamage(Enemy, Hit));
	TestFalse(TEXT("다른 적은 맞지 않는다 (통과)"), Projectile->TryDamage(OtherEnemy, Hit));
	TestEqual(TEXT("다른 적 HP 그대로"), GetHealth(OtherEnemy), OtherEnemy->GetEnemyData()->MaxHealth);
	TestTrue(TEXT("플레이어는 맞는다"), Projectile->TryDamage(Player, Hit));
	TestEqual(TEXT("플레이어 HP 감소"), GetHealth(Player), 100.f - Data->AttackDamage);
	TestTrue(TEXT("맞힌 탄은 사라진다"), !IsValid(Projectile) || Projectile->IsActorBeingDestroyed());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownEnemyIdleTest, "TopDown.Enemy.IdleWhenNoTargetOrGameOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownEnemyIdleTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(600, 0, TestZ));
	AEnemyAIController* AI = GetAI(Enemy);
	if (!TestNotNull(TEXT("AI"), AI))
	{
		return false;
	}
	TestEqual(TEXT("플레이어가 없으면 대기"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Idle));

	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	TestEqual(TEXT("플레이어가 생기면 추적"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Chase));

	TW.World->GetGameState<ATopDownGameState>()->SetGameOver();
	Enemy->ConsumeMovementInputVector();
	TestEqual(TEXT("게임 오버면 대기"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Idle));
	TestTrue(TEXT("게임 오버면 움직이지 않는다"), Enemy->GetPendingMovementInputVector().IsNearlyZero());

	// 적이 죽으면 컨트롤러가 떨어지고 일정 시간 뒤 사라진다
	Damage(Enemy, 9999.f, Player->GetController());
	TestNull(TEXT("죽으면 AI가 떨어진다"), Enemy->GetController());
	TestTrue(TEXT("죽으면 수명이 설정된다(곧 사라짐)"), Enemy->GetLifeSpan() > 0.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownEnemySpawnTest, "TopDown.Game.EnemySpawning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownEnemySpawnTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	ATopDownGameMode* GameMode = TW.World->GetAuthGameMode<ATopDownGameMode>();
	if (!TestNotNull(TEXT("GameMode"), GameMode))
	{
		return false;
	}

	// 이 테스트는 "한 번에 한 마리" 기준이다. 무리로 나오는 러너와 쿨다운이 있는 엘리트는 TopDown.Content 테스트에서 따로 본다.
	{
		FEnemySpawnEntry Melee;
		Melee.EnemyClass = StaticLoadClass(AEnemyBase::StaticClass(), nullptr, MeleeEnemyClassPath);
		GameMode->SetSpawnTable({ Melee });
	}

	// 바닥이 없으면 스폰하지 않는다 (아레나 밖에 생겨서 떨어지는 것 방지)
	TestNull(TEXT("바닥이 없으면 스폰하지 않는다"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));

	// 바닥: 3000 x 3000 cm 판. 윗면이 Z = 0이 되게 놓는다.
	AStaticMeshActor* Floor = TW.World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->SetActorScale3D(FVector(30, 30, 1));
	// 엔진 맵 템플릿의 바닥과 같은 설정(Movable + BlockAllDynamic = 오브젝트 타입 WorldDynamic)으로 둔다.
	// 처음에 WorldStatic 바닥으로만 테스트해서, 실제 아레나에서 바닥을 못 찾는 버그를 놓쳤다.
	Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	TestEqual(TEXT("테스트 바닥은 WorldDynamic (템플릿 바닥과 같음)"),
		static_cast<int32>(Floor->GetStaticMeshComponent()->GetCollisionObjectType()), static_cast<int32>(ECC_WorldDynamic));

	AEnemyBase* First = GameMode->TrySpawnEnemyAround(FVector::ZeroVector);
	if (TestNotNull(TEXT("바닥이 있으면 스폰한다"), First))
	{
		const FVector Location = First->GetActorLocation();
		const float Distance = FVector::Dist2D(Location, FVector::ZeroVector);
		AddInfo(FString::Printf(TEXT("스폰 위치 %s, 거리 %.0f"), *Location.ToString(), Distance));
		TestTrue(TEXT("플레이어 주변 원형 띠(900~1300) 안에 스폰"), Distance >= 899.f && Distance <= 1301.f);
		const float HalfHeight = First->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		// FVector 성분은 double(LWC)이라 float 기대값과 섞으면 TestEqual 오버로드가 모호해진다.
		TestEqual(TEXT("바닥 위에 선다"), static_cast<float>(Location.Z), HalfHeight + 2.f, 1.f);
		TestEqual(TEXT("살아 있는 적 1"), GameMode->GetAliveEnemyCount(), 1);
	}

	// 최대 수까지만 스폰한다 (BP 기본값 12)
	for (int32 i = 0; i < 30; ++i)
	{
		GameMode->TrySpawnEnemyAround(FVector::ZeroVector);
	}
	const int32 MaxAlive = GameMode->GetAliveEnemyCount();
	AddInfo(FString::Printf(TEXT("최대치까지 스폰 후 살아 있는 적: %d"), MaxAlive));
	TestEqual(TEXT("최대 12마리"), MaxAlive, 12);
	TestNull(TEXT("최대 수에서는 더 스폰하지 않는다"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));

	// 한 마리가 죽으면 수가 줄고 다시 스폰할 수 있다
	APlayerController* PC = TW.World->SpawnActor<APlayerController>();
	Damage(First, 9999.f, PC);
	TestEqual(TEXT("적이 죽으면 살아 있는 수 감소"), GameMode->GetAliveEnemyCount(), MaxAlive - 1);
	TestEqual(TEXT("플레이어가 죽인 것이므로 처치 수 +1"), TW.World->GetGameState<ATopDownGameState>()->GetKillCount(), 1);
	AEnemyBase* Refill = GameMode->TrySpawnEnemyAround(FVector::ZeroVector);
	TestNotNull(TEXT("자리가 생기면 다시 스폰"), Refill);

	// 게임 오버면 스폰하지 않는다. "최대 수라서 못 하는 경우"와 구분하려고 먼저 한 자리를 비운다.
	Damage(Refill, 9999.f, PC);
	TestTrue(TEXT("자리 하나 비움"), GameMode->GetAliveEnemyCount() < MaxAlive);
	TW.World->GetGameState<ATopDownGameState>()->SetGameOver();
	TestNull(TEXT("게임 오버면 자리가 있어도 스폰하지 않는다"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
