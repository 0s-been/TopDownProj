// 콘텐츠 추가 자동화 테스트: 엘리트(돌진·내려찍기), 러너(무리 스폰), 플레이어 콤보·차징·대시 베기.
// 이 테스트 월드에서는 이동 컴포넌트가 첫 프레임 뒤로 움직이지 않으므로(PIE에서는 정상),
// 돌진처럼 "움직인 결과"가 필요한 곳은 위치를 직접 옮겨서 판정만 확인한다.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerCharacter.h"
#include "Character/TopDownCharacterBase.h"
#include "Combat/AreaIndicator.h"
#include "Combat/HitReactionComponent.h"
#include "Combat/TopDownDamageType.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyBase.h"
#include "Enemy/EnemyData.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Character/UltimateComponent.h"
#include "Combat/GroundScar.h"
#include "Combat/BladeTornado.h"
#include "Combat/ShellCasing.h"
#include "Combat/MeshBurst.h"
#include "Combat/MortarShell.h"
#include "Combat/UltimateThrust.h"
#include "UI/HUDViewModel.h"
#include "UI/HUDWidget.h"
#include "Combat/ShotgunBlast.h"
#include "Combat/Projectile.h"
#include "Game/GroundDecorator.h"
#include "Item/AmmoPickup.h"
#include "Item/PickupBase.h"
#include "Game/TopDownGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#include "Tests/TopDownTestHelpers.h"

using namespace TopDownTests;

namespace TopDownContentTests
{
	const TCHAR* BruteClassPath = TEXT("/Game/Enemy/BP_EnemyBrute.BP_EnemyBrute_C");
	const TCHAR* RunnerClassPath = TEXT("/Game/Enemy/BP_EnemyRunner.BP_EnemyRunner_C");
	const TCHAR* DTMeleePath = TEXT("/Game/Combat/DT_Melee.DT_Melee_C");

	APlayerCharacter* SpawnPossessedPlayer(FScopedTestWorld& TW, const FVector& Location)
	{
		APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, Location);
		if (APlayerController* PC = TW.World->SpawnActor<APlayerController>(); Player && PC)
		{
			PC->Possess(Player);
		}
		return Player;
	}

	// 플레이어 쪽을 보는 엘리트
	AEnemyBase* SpawnBrute(FScopedTestWorld& TW, const FVector& Location)
	{
		return TW.Spawn<AEnemyBase>(BruteClassPath, Location, (FVector(0, 0, TestZ) - Location).Rotation());
	}

	void HitWithMelee(AActor* Target)
	{
		UClass* DT = StaticLoadClass(UDamageType::StaticClass(), nullptr, DTMeleePath);
		FHitResult Hit;
		UGameplayStatics::ApplyPointDamage(Target, 1.f, FVector::ForwardVector, Hit, nullptr, nullptr, DT);
	}

	int32 CountIndicators(UWorld* World, EAreaIndicatorMode Mode)
	{
		int32 Count = 0;
		for (TActorIterator<AAreaIndicator> It(World); It; ++It)
		{
			Count += It->GetMode() == Mode ? 1 : 0;
		}
		return Count;
	}
}

using namespace TopDownContentTests;

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownBruteChargeTest, "TopDown.Content.EliteCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownBruteChargeTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	AEnemyBase* Brute = SpawnBrute(TW, FVector(800, 0, TestZ));
	AEnemyAIController* AI = Brute ? Cast<AEnemyAIController>(Brute->GetController()) : nullptr;
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("엘리트와 AI"), AI))
	{
		return false;
	}
	const UEnemyData* Data = Brute->GetEnemyData();
	TestEqual(TEXT("엘리트 데이터 적용 (HP)"), GetHealth(Brute), Data->MaxHealth);
	TestTrue(TEXT("일반 근거리보다 체력이 높다"), Data->MaxHealth >= 150.f);

	// 800cm: 내려찍기 거리(280) 밖, 돌진 거리(1100) 안 → 돌진 준비
	AI->TickBehavior();
	TestEqual(TEXT("멀면 돌진 패턴"), static_cast<int32>(Brute->GetCurrentPattern()), static_cast<int32>(EEnemyAttackPattern::Charge));
	TestTrue(TEXT("기를 모으는 중 = 공격 중"), Brute->IsAttacking());
	TestFalse(TEXT("아직 달리지 않는다"), Brute->IsCharging());
	TestFalse(TEXT("돌진 방향은 고정 → 대상을 따라 돌지 않는다"), Brute->ShouldFaceTarget());
	TestTrue(TEXT("돌진 방향 = 기를 모을 때 플레이어 쪽(-X)"), Brute->GetChargeDirection().Equals(FVector(-1, 0, 0), 0.01));
	const AAreaIndicator* Telegraph = Brute->GetTelegraph();
	TestTrue(TEXT("바닥에 돌진 경로(직사각형) 예고"), Telegraph && Telegraph->GetShape() == EAreaShape::Rect && Telegraph->GetMode() == EAreaIndicatorMode::Telegraph);

	// 기 모으기 0.5초가 지나면 달리기 시작
	TW.Advance(Data->ChargeWindup + 0.02f);
	AI->TickBehavior();
	TestTrue(TEXT("기를 모은 뒤 돌진 시작"), Brute->IsCharging());
	TestNull(TEXT("달리기 시작하면 예고는 지운다"), Brute->GetTelegraph());
	TestEqual(TEXT("아직 멀리 있어 맞지 않음"), GetHealth(Player), 100.f);

	// 돌진 중에는 슈퍼아머: 맞아도 경직되지 않고 계속 달린다
	HitWithMelee(Brute);
	TestFalse(TEXT("돌진 중 경직 없음"), Brute->IsStaggered());
	AI->TickBehavior();
	TestTrue(TEXT("맞아도 돌진 계속"), Brute->IsCharging());

	// 플레이어 옆까지 달려왔다고 치고(테스트 월드에서는 이동 컴포넌트가 돌지 않음) 판정을 확인한다
	Brute->SetActorLocation(Player->GetActorLocation() + FVector(90, 0, 0));
	AI->TickBehavior();
	TestEqual(TEXT("돌진에 닿으면 ChargeDamage"), GetHealth(Player), 100.f - Data->ChargeDamage);
	TW.Advance(0.6f); // 플레이어 무적 시간도 지나게
	AI->TickBehavior();
	TestEqual(TEXT("한 번의 돌진은 한 번만 맞힌다"), GetHealth(Player), 100.f - Data->ChargeDamage);

	// 돌진이 끝나면 멈추고, 돌진은 쿨다운이라 바로 다시 쓰지 않는다
	TestFalse(TEXT("돌진 시간이 지나면 끝"), Brute->IsCharging());
	Brute->SetActorLocation(FVector(800, 0, TestZ));
	TW.Advance(Data->AttackCooldown + 0.05f);
	AI->TickBehavior();
	TestFalse(TEXT("돌진 쿨다운 중에는 다시 돌진하지 않는다"), Brute->GetCurrentPattern() == EEnemyAttackPattern::Charge);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownBruteSlamTest, "TopDown.Content.EliteSlam",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownBruteSlamTest::RunTest(const FString& Parameters)
{
	// 1) 원 안에 남아 있으면 맞는다
	{
		FScopedTestWorld TW;
		APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
		AEnemyBase* Brute = SpawnBrute(TW, FVector(200, 0, TestZ));
		AEnemyAIController* AI = Brute ? Cast<AEnemyAIController>(Brute->GetController()) : nullptr;
		if (!TestNotNull(TEXT("엘리트와 AI"), AI))
		{
			return false;
		}
		const UEnemyData* Data = Brute->GetEnemyData();
		AI->TickBehavior();
		TestEqual(TEXT("가까우면 내려찍기 패턴"), static_cast<int32>(Brute->GetCurrentPattern()), static_cast<int32>(EEnemyAttackPattern::Slam));
		const AAreaIndicator* Telegraph = Brute->GetTelegraph();
		TestTrue(TEXT("바닥에 원형 예고"), Telegraph && Telegraph->GetShape() == EAreaShape::Circle);
		TestTrue(TEXT("내려찍기는 대상을 계속 바라본다"), Brute->ShouldFaceTarget());

		TW.Advance(Data->SlamWindup * 0.5f);
		AI->TickBehavior();
		TestEqual(TEXT("원이 다 차기 전에는 맞지 않는다"), GetHealth(Player), 100.f);
		TW.Advance(Data->SlamWindup * 0.5f + 0.02f);
		AI->TickBehavior();
		TestEqual(TEXT("원 안: SlamDamage"), GetHealth(Player), 100.f - Data->SlamDamage);
		TestEqual(TEXT("충격 섬광 표시"), CountIndicators(TW.World, EAreaIndicatorMode::Flash), 1);
		TestTrue(TEXT("바깥쪽(+X → 플레이어는 -X)으로 밀려난다"), Player->GetCharacterMovement()->PendingLaunchVelocity.X < -1.f);
	}

	// 2) 원이 차는 동안 원 밖으로 나가면 피한다
	{
		FScopedTestWorld TW;
		APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
		AEnemyBase* Brute = SpawnBrute(TW, FVector(200, 0, TestZ));
		AEnemyAIController* AI = Brute ? Cast<AEnemyAIController>(Brute->GetController()) : nullptr;
		if (!TestNotNull(TEXT("엘리트와 AI"), AI))
		{
			return false;
		}
		const UEnemyData* Data = Brute->GetEnemyData();
		AI->TickBehavior();
		Player->SetActorLocation(FVector(200 - Data->SlamRadius - 80.f, 0, TestZ));
		TW.Advance(Data->SlamWindup + 0.02f);
		AI->TickBehavior();
		TestEqual(TEXT("원 밖으로 나가면 맞지 않는다"), GetHealth(Player), 100.f);
	}

	// 3) 준비 중에 경직을 주면 끊긴다 (엘리트는 경직이 짧지만 0은 아님)
	{
		FScopedTestWorld TW;
		APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
		AEnemyBase* Brute = SpawnBrute(TW, FVector(200, 0, TestZ));
		AEnemyAIController* AI = Brute ? Cast<AEnemyAIController>(Brute->GetController()) : nullptr;
		if (!TestNotNull(TEXT("엘리트와 AI"), AI))
		{
			return false;
		}
		AI->TickBehavior();
		HitWithMelee(Brute);
		AI->TickBehavior();
		TestFalse(TEXT("경직으로 내려찍기 취소"), Brute->IsAttacking());
		TestNull(TEXT("취소되면 예고도 사라진다"), Brute->GetTelegraph());
		// 원래 판정 시각(SlamWindup)이 지나도 맞지 않는다. 경직이 풀린 뒤 AI가 새로 시작한 내려찍기는
		// 그 시각보다 늦게(경직 시간만큼) 들어오므로 여기서는 섞이지 않는다.
		TW.Advance(Brute->GetEnemyData()->SlamWindup + 0.02f);
		TestEqual(TEXT("끊긴 내려찍기로는 피해 없음"), GetHealth(Player), 100.f);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownRunnerTest, "TopDown.Content.RunnerAndSpawnRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownRunnerTest::RunTest(const FString& Parameters)
{
	// 러너: 빠르고 약하며 짧은 준비 뒤에 문다
	{
		FScopedTestWorld TW;
		APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
		AEnemyBase* Runner = TW.Spawn<AEnemyBase>(RunnerClassPath, FVector(100, 0, TestZ), FRotator(0, 180, 0));
		AEnemyAIController* AI = Runner ? Cast<AEnemyAIController>(Runner->GetController()) : nullptr;
		if (!TestNotNull(TEXT("러너와 AI"), AI))
		{
			return false;
		}
		const UEnemyData* Data = Runner->GetEnemyData();
		const UEnemyData* MeleeData = GetDefault<AEnemyBase>(StaticLoadClass(AEnemyBase::StaticClass(), nullptr, MeleeEnemyClassPath))->GetEnemyData();
		TestTrue(TEXT("러너는 근거리 적보다 빠르다"), Data->MoveSpeed > MeleeData->MoveSpeed);
		TestTrue(TEXT("러너는 근거리 적보다 약하다"), Data->MaxHealth < MeleeData->MaxHealth);
		TestTrue(TEXT("러너는 준비 시간이 짧다"), Data->AttackWindup < MeleeData->AttackWindup);
		TestTrue(TEXT("러너는 몸이 작다"), Runner->GetCapsuleComponent()->GetScaledCapsuleRadius() < 34.f);

		AI->TickBehavior();
		TW.Advance(Data->AttackWindup + 0.02f);
		AI->TickBehavior();
		TestEqual(TEXT("러너 공격"), GetHealth(Player), 100.f - Data->AttackDamage);
	}

	// 스폰 규칙: 러너는 무리(3)로, 엘리트는 쿨다운이 지나야 하고 동시에 1마리까지
	{
		FScopedTestWorld TW;
		ATopDownGameMode* GameMode = TW.World->GetAuthGameMode<ATopDownGameMode>();
		AStaticMeshActor* Floor = TW.World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Floor->SetActorScale3D(FVector(40, 40, 1));
		Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAllDynamic"));

		FEnemySpawnEntry Runner;
		Runner.EnemyClass = StaticLoadClass(AEnemyBase::StaticClass(), nullptr, RunnerClassPath);
		Runner.GroupSize = 3;
		GameMode->SetSpawnTable({ Runner });
		TestNotNull(TEXT("러너 스폰"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));
		TestEqual(TEXT("러너는 3마리가 한 번에 나온다"), GameMode->GetAliveEnemyCount(), 3);

		FEnemySpawnEntry Brute;
		Brute.EnemyClass = StaticLoadClass(AEnemyBase::StaticClass(), nullptr, BruteClassPath);
		Brute.SpawnCooldown = 1.f;
		Brute.MaxAlive = 1;
		GameMode->SetSpawnTable({ Brute });
		TestNull(TEXT("엘리트는 시작 직후에는 나오지 않는다 (쿨다운)"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));
		TW.Advance(1.05f);
		AEnemyBase* First = GameMode->TrySpawnEnemyAround(FVector::ZeroVector);
		TestNotNull(TEXT("쿨다운이 지나면 엘리트가 나온다"), First);
		TW.Advance(1.05f);
		TestNull(TEXT("엘리트는 동시에 1마리까지"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));
		if (First)
		{
			Damage(First, 9999.f);
			TestNotNull(TEXT("죽으면 (쿨다운도 지났으므로) 다시 나올 수 있다"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));
			TestNull(TEXT("방금 나왔으니 다시 쿨다운"), GameMode->TrySpawnEnemyAround(FVector::ZeroVector));
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownComboTest, "TopDown.Content.MeleeCombo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownComboTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	AActor* Front = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(150, 0, TestZ));
	AActor* Behind = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(-150, 0, TestZ));
	AActor* FarFront = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(420, 0, TestZ));
	AActor* OutOfTornado = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(-700, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("더미"), FarFront) || !TestNotNull(TEXT("더미"), OutOfTornado))
	{
		return false;
	}

	// 1타: 전방 반타원
	TestEqual(TEXT("처음은 1타"), Player->GetComboIndex(), 0);
	Player->MeleeAttack();
	TestEqual(TEXT("1타"), static_cast<int32>(Player->GetLastMeleeAttack()), static_cast<int32>(EMeleeAttackKind::Combo1));
	TestEqual(TEXT("1타 정면 20"), GetHealth(Front), 80.f);
	TestEqual(TEXT("1타 뒤쪽은 안 맞음"), GetHealth(Behind), 100.f);

	// 발밑 링의 콤보 표시: 방금 때리면 1, 콤보가 끊길 때(0.9초)까지 줄어든다
	TestEqual(TEXT("1타 직후 콤보 표시 1"), Player->GetComboWindowRatio(), 1.f, 0.01f);

	// 2타: 같은 범위, 방향만 반대
	TW.Advance(0.45f);
	TestEqual(TEXT("0.45초 뒤 콤보 표시 절반"), Player->GetComboWindowRatio(), 0.5f, 0.03f);
	Player->MeleeAttack();
	TestEqual(TEXT("2타"), static_cast<int32>(Player->GetLastMeleeAttack()), static_cast<int32>(EMeleeAttackKind::Combo2));
	TestEqual(TEXT("2타 정면 20"), GetHealth(Front), 60.f);
	TestEqual(TEXT("2타도 멀리 앞(420)까지 닿는다 (1타와 같은 범위)"), GetHealth(FarFront), 60.f);
	TestEqual(TEXT("2타도 뒤쪽은 안 맞음"), GetHealth(Behind), 100.f);

	// 3타: 주변 원형 회전 베기, 데미지 2배. 뒤쪽도 맞고, 원 밖(420)은 안 맞음
	TW.Advance(0.45f);
	Player->MeleeAttack();
	TestEqual(TEXT("3타 = 회전 베기"), static_cast<int32>(Player->GetLastMeleeAttack()), static_cast<int32>(EMeleeAttackKind::Spin));
	TestEqual(TEXT("3타 정면 40 (2배)"), GetHealth(Front), 20.f);
	TestEqual(TEXT("3타는 뒤쪽도 맞는다"), GetHealth(Behind), 60.f);
	TestEqual(TEXT("회전 베기 원(380) 밖은 안 맞음"), GetHealth(FarFront), 60.f);
	TestTrue(TEXT("3타 뒤에는 쿨타임이 더 길다"), Player->GetSkillCooldownDuration(EPlayerSkill::Melee) > 0.5f);

	// 3타 뒤에는 다시 1타. 콤보 표시(발밑 링)도 꺼진다.
	TestEqual(TEXT("3타 다음은 1타"), Player->GetComboIndex(), 0);
	TestEqual(TEXT("3타 뒤에는 콤보 표시 없음"), Player->GetComboWindowRatio(), 0.f);

	// 3타 뒤 칼날 용오름: 회전 베기 원의 1.5배(570) 안에 같은 데미지(40)를 0.5초 동안 5틱(8씩)
	ABladeTornado* Tornado = Player->GetLastBladeTornado();
	if (TestNotNull(TEXT("3타 뒤 칼날 용오름이 생긴다"), Tornado))
	{
		TestEqual(TEXT("용오름 반지름 = 회전 베기 x 1.5"), Tornado->GetRadius(), 570.f, 0.1f);
		// 이 테스트 월드에서는 새로 생긴 액터가 Tick하지 않으므로(PIE에서는 정상) 용오름 시간을 직접 흘린다
		auto StepTornado = [&](float Seconds)
		{
			for (float T = 0.f; T < Seconds - KINDA_SMALL_NUMBER; T += 1.f / 60.f)
			{
				Tornado->Advance(1.f / 60.f);
			}
		};
		StepTornado(0.1f);
		TestEqual(TEXT("회전 베기가 다 돈 뒤에 솟구친다 (아직 틱 없음)"), Tornado->GetTicksDone(), 0);
		TestEqual(TEXT("용오름 전에는 420 더미 그대로"), GetHealth(FarFront), 60.f);
		StepTornado(0.6f);
		TestEqual(TEXT("0.5초 안에 5틱"), Tornado->GetTicksDone(), 5);
		TestEqual(TEXT("5틱 모두 적을 벤다"), Tornado->GetTicksWithHit(), 5);
		TestEqual(TEXT("회전 베기 밖(420)도 용오름 안이라 40"), GetHealth(FarFront), 20.f);
		TestEqual(TEXT("뒤쪽도 40"), GetHealth(Behind), 20.f);
		TestEqual(TEXT("용오름 밖(700)은 안 맞음"), GetHealth(OutOfTornado), 100.f);
		TestTrue(TEXT("칼날이 돈다"), Tornado->GetVisibleBladeCount() > 10);
		TestTrue(TEXT("바닥 잔해가 솟는다"), Tornado->GetVisibleDebrisCount() > 5);
		TestTrue(TEXT("바닥에 회오리 자국"), Tornado->GetScarOpacity() > 0.5f);
	}

	// 콤보 중간에 쉬면 1타로 돌아간다
	TW.Advance(0.8f);
	Player->MeleeAttack(); // 1타
	TW.Advance(1.2f);
	TestEqual(TEXT("ComboResetTime이 지나면 1타부터"), Player->GetComboIndex(), 0);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownChargedTest, "TopDown.Content.MeleeCharged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownChargedTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	// 넉백 확인 대상은 근거리 적(더미는 이동이 꺼져 있어 넉백을 받을 수 없다).
	// 두 번 맞아도 죽지 않도록 테스트에서 HP를 넉넉히 둔다(죽으면 넉백·경직을 확인할 수 없다).
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(800, 0, TestZ), FRotator(0, 180, 0));
	if (Enemy)
	{
		Enemy->GetHealthComponent()->InitializeHealth(200.f);
	}
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("적"), Enemy))
	{
		return false;
	}
	const float EnemyHealth = GetHealth(Enemy);

	// 짧게 누르면 콤보 1타
	Player->MeleePressed();
	TW.Advance(0.05f);
	TestFalse(TEXT("짧게 누르는 중에는 차징 표시 없음"), Player->IsChargingMelee());
	Player->MeleeReleased();
	TestEqual(TEXT("짧은 클릭 = 콤보 1타"), static_cast<int32>(Player->GetLastMeleeAttack()), static_cast<int32>(EMeleeAttackKind::Combo1));
	TestEqual(TEXT("1타는 800까지 닿지 않는다"), GetHealth(Enemy), EnemyHealth);

	// 범위: 첫 타 = 대시 베기(600 x ±156)의 0.75배에 앞쪽만 1.5배 = 앞 675 x ±117 (뒤쪽 변 = 플레이어 위치).
	// 파도 i = 뒤쪽 변은 그대로, 앞으로 255(170 x 1.5) x i, 옆으로 170 x i 커진 직사각형의 ㄷ자 띠:
	// 파도 1 = 앞 930 x ±287, 파도 2 = 앞 1185 x ±457.
	TestEqual(TEXT("첫 타 길이 = 대시 거리 x 0.75 x 앞쪽 1.5"), Player->GetChargedFirstLength(), 675.f, 0.5f);
	TestEqual(TEXT("첫 타 반폭 = 대시 베기 반폭 x 0.75 (좌우는 그대로)"), Player->GetChargedFirstHalfWidth(), 117.f, 0.5f);

	// 판정용 더미 (1타가 끝난 뒤에 세워서 1타에 맞지 않게 한다). 캡슐 반지름(34)만큼 여유가 있다.
	AActor* Near = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(250, 0, TestZ));      // 첫 직사각형 안 → 첫 타만
	AActor* Side = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(200, 220, TestZ));    // 옆 220: 첫 타 밖, 파도 1 옆 띠
	AActor* SideWide = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(300, 400, TestZ)); // 옆 400: 파도 2 옆 띠
	AActor* FrontFar = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(1100, 0, TestZ)); // 앞 1100: 파도 2 앞 띠
	AActor* Behind = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(-250, 0, TestZ));   // 플레이어 뒤: 파도가 뒤로는 커지지 않음
	AActor* Far = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(1300, 0, TestZ));      // 앞 1300: 가장 큰 사각형(1185+34) 밖
	AActor* SideOut = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(225, 520, TestZ)); // 옆 520: 반폭(457+34) 밖

	// 꾹 누르면 차징: 다 찬 뒤 떼면 차징 공격
	TW.Advance(0.5f);
	Player->MeleePressed();
	TW.Advance(0.3f);
	TestTrue(TEXT("누르고 있으면 차징 중"), Player->IsChargingMelee());
	TestTrue(TEXT("아직 덜 참"), Player->GetMeleeChargeRatio() < 1.f);
	TW.Advance(0.4f);
	TestEqual(TEXT("ChargeTime이 지나면 다 참"), Player->GetMeleeChargeRatio(), 1.f);

	// 차징 연출: 카메라가 다가가고 알갱이가 보인다 (Tick이 적용)
	for (int32 i = 0; i < 5; ++i)
	{
		Player->Tick(0.1f);
	}
	TestTrue(TEXT("차징 중 카메라 줌"), Player->GetChargeZoomAlpha() > 0.3f);
	TestTrue(TEXT("차징 중 알갱이가 모여든다"), Player->IsChargeMoteVisible());
	TestTrue(TEXT("차징 중 검을 머리 위로 든다"), Player->GetWeaponPitch() > 90.f);
	TestTrue(TEXT("차징 중 루프음"), Player->IsChargeHumActive());

	Player->MeleeReleased();
	Player->Tick(0.01f);
	TestFalse(TEXT("떼면 루프음 끝"), Player->IsChargeHumActive());
	TestEqual(TEXT("다 차고 떼면 차징 공격"), static_cast<int32>(Player->GetLastMeleeAttack()), static_cast<int32>(EMeleeAttackKind::Charged));
	TestFalse(TEXT("떼면 차징 끝"), Player->IsChargingMelee());
	TestTrue(TEXT("떼는 순간 알갱이 방출"), Player->IsChargeMoteVisible());

	// 첫 타: 앞 직사각형만, 데미지 2.5배(50)
	TestEqual(TEXT("첫 타: 앞의 대상"), GetHealth(Near), 50.f);
	TestEqual(TEXT("첫 타는 옆 220까지 안 닿음"), GetHealth(Side), 100.f);
	TestEqual(TEXT("첫 타는 800까지 안 닿음 (675 + 반지름)"), GetHealth(Enemy), EnemyHealth);
	TestEqual(TEXT("첫 타는 뒤를 안 침"), GetHealth(Behind), 100.f);
	TestTrue(TEXT("파도가 남아 있다"), Player->IsChargedWaveActive());

	// 파도 1 (0.24초 뒤): 앞과 옆으로 한 단계 커진 사각형의 ㄷ자 띠
	TW.Advance(0.25f);
	Player->UpdateChargedWaves();
	TestEqual(TEXT("파도 1: 옆 대상"), GetHealth(Side), 50.f);
	TestEqual(TEXT("파도 1: 800 적 (앞 띠)"), GetHealth(Enemy), EnemyHealth - 50.f);
	TestEqual(TEXT("첫 직사각형 안쪽은 테두리 파도에 안 맞음"), GetHealth(Near), 50.f);
	TestEqual(TEXT("파도 1은 옆 400까지 안 닿음"), GetHealth(SideWide), 100.f);
	TestEqual(TEXT("파도 1은 앞 1100까지 안 닿음"), GetHealth(FrontFar), 100.f);
	TestEqual(TEXT("내려찍은 검이 바닥에 박혀 있다"), Player->GetWeaponPitch(), -25.f, 1.f);

	// 앞 띠에서 맞은 적은 앞으로 밀려난다 → 다음 파도의 띠에 다시 맞는다 (테스트 월드에서는 이동이 돌지 않아 위치를 옮겨 흉내 낸다)
	TestTrue(TEXT("앞(+X)으로 밀려난다"), Enemy->GetCharacterMovement()->PendingLaunchVelocity.X > 100.f);
	Enemy->SetActorLocation(FVector(1000, 0, TestZ));

	// 파도 2 (0.48초 뒤): 가장 큰 사각형의 ㄷ자 띠
	TW.Advance(0.25f);
	Player->UpdateChargedWaves();
	TestEqual(TEXT("파도 2: 앞 1100 대상"), GetHealth(FrontFar), 50.f);
	TestEqual(TEXT("파도 2: 옆 400 대상"), GetHealth(SideWide), 50.f);
	TestEqual(TEXT("밀려난 적은 파도 2에 다시 맞는다"), GetHealth(Enemy), EnemyHealth - 100.f);
	TestEqual(TEXT("파도 1 띠 안쪽(옆 220)은 파도 2에 안 맞음"), GetHealth(Side), 50.f);
	TestEqual(TEXT("파도는 뒤로 커지지 않음"), GetHealth(Behind), 100.f);
	TestEqual(TEXT("가장 큰 사각형 앞쪽 밖은 안 맞음"), GetHealth(Far), 100.f);
	TestEqual(TEXT("가장 큰 사각형 옆쪽 밖은 안 맞음"), GetHealth(SideOut), 100.f);
	TestFalse(TEXT("첫 타 + 파도 2번으로 끝"), Player->IsChargedWaveActive());

	// 부채꼴(산탄) 폭발 효과는 차징에 쓰지 않는다
	int32 Blasts = 0;
	for (TActorIterator<AShotgunBlast> It(TW.World); It; ++It)
	{
		++Blasts;
	}
	TestEqual(TEXT("차징에 부채꼴 폭발 없음"), Blasts, 0);

	// 바닥 표시: 파도는 테두리 띠 모양
	int32 Bands = 0;
	for (TActorIterator<AAreaIndicator> It(TW.World); It; ++It)
	{
		Bands += It->GetShape() == EAreaShape::RectBand ? 1 : 0;
	}
	TestEqual(TEXT("파도 2번 = 테두리 띠 표시 2개"), Bands, 2);

	// 넉백 3배, 경직 2배 (DT_MeleeCharged vs DT_Melee)
	const UTopDownDamageType* Normal = GetDefault<UTopDownDamageType>(StaticLoadClass(UDamageType::StaticClass(), nullptr, DTMeleePath));
	const UTopDownDamageType* Charged = GetDefault<UTopDownDamageType>(StaticLoadClass(UDamageType::StaticClass(), nullptr,
		TEXT("/Game/Combat/DT_MeleeCharged.DT_MeleeCharged_C")));
	TestEqual(TEXT("넉백 3배"), Charged->KnockbackStrength, Normal->KnockbackStrength * 3.f, 0.5f);
	TestEqual(TEXT("경직 2배"), Charged->StaggerDuration, Normal->StaggerDuration * 2.f, 0.001f);
	TestEqual(TEXT("실제로 3배 넉백을 받는다"), static_cast<float>(Enemy->GetCharacterMovement()->PendingLaunchVelocity.X), Charged->KnockbackStrength, 1.f);
	TW.Advance(Normal->StaggerDuration + 0.05f);
	const UHitReactionComponent* Reaction = Enemy->FindComponentByClass<UHitReactionComponent>();
	TestTrue(TEXT("일반 경직 시간이 지나도 아직 경직 중 (2배)"), Reaction && Reaction->IsStaggered());
	TW.Advance(Normal->StaggerDuration);
	TestFalse(TEXT("2배 시간이 지나면 풀림"), Reaction && Reaction->IsStaggered());

	// 방출이 끝나면 알갱이가 사라지고, 카메라는 원래 거리로 돌아온다
	for (int32 i = 0; i < 10; ++i)
	{
		Player->Tick(0.1f);
	}
	TestFalse(TEXT("방출 뒤 알갱이 숨김"), Player->IsChargeMoteVisible());
	TestTrue(TEXT("떼면 카메라가 돌아온다"), Player->GetChargeZoomAlpha() < 0.05f);

	// 차징한 채로 대시해도 차징은 유지된다 (자리를 잡고 내려찍을 수 있게)
	TW.Advance(0.8f);
	Player->MeleePressed();
	TW.Advance(0.3f);
	Player->Dash();
	TestTrue(TEXT("대시해도 차징 유지"), Player->IsChargingMelee());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownDashSlashTest, "TopDown.Content.DashSlash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownDashSlashTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	// 대시 방향(+X, 입력이 없으면 바라보는 방향). 판정은 1.25배: 길이 600 x 1.25 = 750, 폭 156 x 1.25 = 195 (+ 캡슐 34 = 229)
	AActor* OnPathNear = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(250, 0, TestZ));
	AActor* OnPathFar = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(700, 200, TestZ));
	AActor* Beside = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(300, 260, TestZ));
	AActor* Beyond = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(1000, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("더미"), Beyond))
	{
		return false;
	}

	TestFalse(TEXT("대시 중이 아니면 대시 베기 없음"), Player->DashSlash());

	Player->Dash();
	TestTrue(TEXT("대시 중"), Player->IsDashing());
	TestEqual(TEXT("대시 중에는 적(Pawn)을 뚫고 지나간다"), static_cast<int32>(Player->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn)),
		static_cast<int32>(ECR_Ignore));
	Player->MeleePressed();
	TestEqual(TEXT("대시 중 좌클릭 = 대시 베기 (떼기를 기다리지 않음)"), static_cast<int32>(Player->GetLastMeleeAttack()),
		static_cast<int32>(EMeleeAttackKind::DashSlash));
	// 데미지 30을 0.5초 동안 5틱(6씩)으로 나눈다. 첫 틱은 즉시.
	TestEqual(TEXT("첫 틱은 바로 (6)"), GetHealth(OnPathNear), 94.f);
	TestTrue(TEXT("틱이 남아 있다"), Player->IsDashSlashTicking());
	int32 Lines = 0;
	for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
	{
		Lines += It->GetClass()->GetName().Contains(TEXT("DashSlashLines")) ? 1 : 0;
	}
	TestEqual(TEXT("바람을 가르는 선 효과"), Lines, 1);
	TestEqual(TEXT("바닥 직사각형 표시는 없음"), CountIndicators(TW.World, EAreaIndicatorMode::Flash), 0);
	TW.Advance(0.25f);
	Player->UpdateDashSlashTicks();
	TestEqual(TEXT("0.25초까지 3틱 (18)"), GetHealth(OnPathNear), 82.f);
	TW.Advance(0.3f);
	Player->UpdateDashSlashTicks();
	TestFalse(TEXT("5틱으로 끝"), Player->IsDashSlashTicking());
	TestEqual(TEXT("경로 가까운 쪽: 합계 30"), GetHealth(OnPathNear), 70.f);
	TestEqual(TEXT("경로 끝 쪽(앞 700, 옆 200)도 1.25배 범위 안"), GetHealth(OnPathFar), 70.f);
	TestEqual(TEXT("경로 옆(260)은 폭 밖"), GetHealth(Beside), 100.f);
	TestEqual(TEXT("범위 너머(1000)는 안 맞음"), GetHealth(Beyond), 100.f);

	// 대시 한 번에 한 번
	TestFalse(TEXT("같은 대시에서 두 번은 안 됨"), Player->DashSlash());
	Player->MeleeReleased();
	TestEqual(TEXT("대시 베기 뒤 뗌은 아무 공격도 내지 않는다"), static_cast<int32>(Player->GetLastMeleeAttack()),
		static_cast<int32>(EMeleeAttackKind::DashSlash));
	TestEqual(TEXT("추가 피해 없음"), GetHealth(OnPathNear), 70.f);

	// 대시가 끝나면 다시 적과 부딪힌다
	Player->Tick(0.01f);
	TestEqual(TEXT("대시 뒤에는 다시 막힌다"), static_cast<int32>(Player->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn)),
		static_cast<int32>(ECR_Block));
	TestEqual(TEXT("적을 벤 틱 5번 (\"딕\" 5번)"), Player->GetDashSlashTicksWithHit(), 5);

	// 아무도 없는 쪽(-X)으로 대시 베기: 틱은 돌지만 "딕" 소리는 나지 않는다 (버그 수정)
	TW.Advance(1.0f);
	Player->AimAt(FVector(-1000, 0, TestZ));
	Player->Dash();
	Player->MeleePressed();
	Player->MeleeReleased();
	TW.Advance(0.6f);
	Player->UpdateDashSlashTicks();
	TestFalse(TEXT("빈 대시 베기도 틱은 끝까지"), Player->IsDashSlashTicking());
	TestEqual(TEXT("벤 적이 없으면 \"딕\" 없음"), Player->GetDashSlashTicksWithHit(), 0);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownWeaponVisualTest, "TopDown.Content.WeaponVisuals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownWeaponVisualTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}

	// 모델: 근접 무기와 샷건 메시가 지정되어 있고, 몸 메시는 몸 기울기 축(VisualPivot) 아래로 옮겨져 있다
	TArray<UStaticMeshComponent*> Meshes;
	Player->GetComponents<UStaticMeshComponent>(Meshes);
	int32 BodyMeshes = 0;
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		// 에디터 전용 표시 메시(카메라 아이콘 CameraProxyMeshComponent 등)는 몸이 아니다
		if (Mesh->IsVisualizationComponent())
		{
			continue;
		}
		const FName Name = Mesh->GetFName();
		if (Name == TEXT("WeaponMesh") || Name == TEXT("ShotgunMesh"))
		{
			TestNotNull(*FString::Printf(TEXT("%s 메시 지정"), *Name.ToString()), Mesh->GetStaticMesh().Get());
			continue;
		}
		++BodyMeshes;
		TestTrue(*FString::Printf(TEXT("%s 는 VisualPivot 아래"), *Name.ToString()),
			Mesh->GetAttachParent() && Mesh->GetAttachParent()->GetFName() == TEXT("VisualPivot"));
	}
	TestTrue(TEXT("몸 메시가 있다"), BodyMeshes > 0);

	// 평소 자세
	TestEqual(TEXT("평소에는 오른쪽 앞(40도)"), Player->GetWeaponYaw(), 40.f, 0.5f);
	TestFalse(TEXT("평소에는 샷건이 안 보인다"), Player->IsShotgunModelShown());

	// 자세 계산이 맞아도 Tick이 꺼져 있으면 화면에 적용되지 않는다 (실제로 있었던 버그: 베이스 클래스가 Tick을 끔)
	TestTrue(TEXT("플레이어 Tick이 켜져 있다"), Player->PrimaryActorTick.bCanEverTick);
	auto FindComp = [Player](const TCHAR* Name) -> USceneComponent*
	{
		TArray<USceneComponent*> Comps;
		Player->GetComponents<USceneComponent>(Comps);
		for (USceneComponent* Comp : Comps)
		{
			if (Comp->GetFName() == Name)
			{
				return Comp;
			}
		}
		return nullptr;
	};
	USceneComponent* WeaponPivot = FindComp(TEXT("WeaponPivot"));
	USceneComponent* ShotgunPivot = FindComp(TEXT("ShotgunPivot"));
	USceneComponent* SlashArc = FindComp(TEXT("SlashArc"));
	if (!TestNotNull(TEXT("무기 축"), WeaponPivot) || !TestNotNull(TEXT("샷건 축"), ShotgunPivot) || !TestNotNull(TEXT("베기 호"), SlashArc))
	{
		return false;
	}

	// 1타: 오른쪽(+90)에서 왼쪽(-90)으로 (베기 호와 같은 방향)
	Player->MeleeAttack();
	TestEqual(TEXT("1타 시작 +90"), Player->GetWeaponYaw(), 90.f, 0.5f);

	// 공격 직후 커서를 돌려도(캐릭터가 90도 돌아도) 무기와 베기 호는 공격한 방향(정면 0도) 기준에 남는다
	Player->SetActorRotation(FRotator(0.f, 90.f, 0.f));
	Player->Tick(1.f / 60.f);
	TestEqual(TEXT("돌아도 무기는 공격 방향 기준 (월드 Yaw 0 + 90)"), Player->GetWeaponWorldYaw(), 90.f, 1.f);
	TestEqual(TEXT("Tick이 무기 축에 실제로 적용한다"), static_cast<float>(FRotator::NormalizeAxis(WeaponPivot->GetComponentRotation().Yaw)),
		static_cast<float>(FRotator::NormalizeAxis(Player->GetWeaponWorldYaw())), 1.f);
	// 베기 호는 바닥에 누워 있고 위젯의 위쪽이 공격 방향의 뒤를 향한다 → 공격 방향(+X)이면 위쪽 벡터는 -X
	TestTrue(TEXT("돌아도 베기 호는 공격 방향에 고정"), SlashArc->GetUpVector().Equals(FVector(-1, 0, 0), 0.05));
	Player->SetActorRotation(FRotator::ZeroRotator);
	TW.Advance(0.09f);
	TestEqual(TEXT("1타 끝 -90"), Player->GetWeaponYaw(), -90.f, 1.f);
	TW.Advance(0.4f);
	TestEqual(TEXT("휘두른 뒤 평소 자세로 돌아온다"), Player->GetWeaponYaw(), 40.f, 0.5f);

	// 2타: 반대 방향
	Player->MeleeAttack();
	TestEqual(TEXT("2타 시작 -90"), Player->GetWeaponYaw(), -90.f, 0.5f);
	TW.Advance(0.45f);

	// 3타: 뒤(180)에서 시작해 한 바퀴
	Player->MeleeAttack();
	TestEqual(TEXT("3타 시작 180"), Player->GetWeaponYaw(), 180.f, 0.5f);
	// 0.18초 한 바퀴(ease-out)의 약 0.065초 지점: 진행 60% → 뒤(180)에서 216도 돈 -36도 근처
	TW.Advance(0.06f);
	TestTrue(TEXT("3타 중간에는 정면 근처를 지난다"), FMath::Abs(Player->GetWeaponYaw()) < 60.f);
	TW.Advance(0.6f);
	TestEqual(TEXT("한 바퀴 돈 뒤에도 평소 자세로"), static_cast<float>(FRotator::NormalizeAxis(Player->GetWeaponYaw())), 40.f, 0.5f);

	// 샷건: 모델이 나타나고 반동으로 젖혀졌다가 돌아오고, 잠시 뒤 다시 근접 무기
	Player->FireShotgun();
	TestTrue(TEXT("쏘면 샷건이 보인다"), Player->IsShotgunModelShown());
	// 총구는 캐릭터 앞쪽
	TestTrue(TEXT("총구 위치는 캐릭터 앞"), FVector::DotProduct(Player->GetShotgunMuzzleLocation() - Player->GetActorLocation(),
		Player->GetActorForwardVector()) > 20.f);
	// 탄피: 튀어나와 연기를 남기며 떨어지고, 바닥에서 튄 뒤 눕는다 (이 테스트 월드에선 새 액터가 Tick하지 않아 직접 흘린다)
	if (AShellCasing* Shell = Player->GetLastShellCasing(); TestNotNull(TEXT("쏘면 탄피가 튀어나온다"), Shell))
	{
		const float FeetZ = Player->GetActorLocation().Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		for (int32 i = 0; i < 120 && !Shell->IsResting(); ++i)
		{
			Shell->Advance(1.f / 60.f);
		}
		TestTrue(TEXT("탄피가 바닥에 눕는다"), Shell->IsResting());
		TestTrue(TEXT("바닥에 닿아 튄다 (소리)"), Shell->GetBounceCount() >= 1);
		TestTrue(TEXT("날아가며 연기를 남긴다"), Shell->GetSmokePuffCount() >= 3);
		TestEqual(TEXT("바닥 높이에 눕는다"), static_cast<float>(Shell->GetActorLocation().Z), FeetZ + 2.5f, 1.f);
	}
	TW.Advance(0.06f);
	TestTrue(TEXT("쏜 직후 최대로 젖혀진다"), Player->GetRecoilAlpha() > 0.9f);
	TW.Advance(0.2f);
	const float Mid = Player->GetRecoilAlpha();
	TestTrue(TEXT("천천히 돌아오는 중"), Mid > 0.05f && Mid < 0.9f);
	TW.Advance(0.4f);
	TestEqual(TEXT("반동이 끝남"), Player->GetRecoilAlpha(), 0.f);
	TestFalse(TEXT("잠시 뒤 샷건은 사라진다"), Player->IsShotgunModelShown());
	Player->Tick(1.f / 60.f);
	TestFalse(TEXT("Tick 뒤 샷건 모델이 실제로 숨는다"), ShotgunPivot->IsVisible());
	TestTrue(TEXT("Tick 뒤 검이 다시 보인다"), WeaponPivot->IsVisible());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownShotgunMagazineTest, "TopDown.Content.ShotgunMagazine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownShotgunMagazineTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}
	auto CountPellets = [&TW]()
	{
		int32 Count = 0;
		for (TActorIterator<AShotgunPellet> It(TW.World); It; ++It)
		{
			++Count;
		}
		return Count;
	};

	TestEqual(TEXT("처음 탄 2발"), Player->GetShotgunAmmo(), 2);

	// 캐릭터 오른쪽의 탄 표시: 화면 공간 위젯, 위젯 클래스 지정, Pivot이 왼쪽 밖이라 붙은 지점의 오른쪽에 그린다
	{
		const UWidgetComponent* AmmoWidget = nullptr;
		TArray<UWidgetComponent*> Widgets;
		Player->GetComponents<UWidgetComponent>(Widgets);
		for (const UWidgetComponent* Widget : Widgets)
		{
			AmmoWidget = Widget->GetFName() == TEXT("ShotgunAmmoWidget") ? Widget : AmmoWidget;
		}
		if (TestNotNull(TEXT("탄 표시 컴포넌트"), AmmoWidget))
		{
			TestNotNull(TEXT("탄 표시 위젯 클래스"), AmmoWidget->GetWidgetClass().Get());
			TestEqual(TEXT("화면 공간"), static_cast<int32>(AmmoWidget->GetWidgetSpace()), static_cast<int32>(EWidgetSpace::Screen));
			TestTrue(TEXT("캐릭터 오른쪽에 그린다 (Pivot X < 0)"), AmmoWidget->GetPivot().X < 0.f);
		}
	}
	Player->FireShotgun();
	TestEqual(TEXT("1발째: 투사체 7개"), CountPellets(), 7);
	TestEqual(TEXT("1발 남음"), Player->GetShotgunAmmo(), 1);
	TestTrue(TEXT("반동으로 뒤(-X)로 밀린다"), Player->GetCharacterMovement()->PendingLaunchVelocity.X < -100.f);

	// 연사 간격(0.4초) 안에는 못 쏜다
	Player->FireShotgun();
	TestEqual(TEXT("간격 안에서는 안 나감"), CountPellets(), 7);

	TW.Advance(0.45f);
	Player->FireShotgun();
	TestEqual(TEXT("2발째: 투사체 14개"), CountPellets(), 14);
	TestEqual(TEXT("탄 소진"), Player->GetShotgunAmmo(), 0);
	TestTrue(TEXT("재장전 5초"), Player->GetSkillCooldownRemaining(EPlayerSkill::Shotgun) > 4.5f);

	// 재장전 중에는 못 쏜다
	TW.Advance(1.f);
	const int32 BeforeReload = CountPellets();
	Player->FireShotgun();
	TestEqual(TEXT("재장전 중에는 안 나감"), CountPellets(), BeforeReload);

	// 재장전이 끝나면 다시 2발
	TW.Advance(4.2f);
	TestEqual(TEXT("재장전 뒤 탄 2발"), Player->GetShotgunAmmo(), 2);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownAmmoPickupTest, "TopDown.Content.AmmoPickupAndMagnet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownAmmoPickupTest::RunTest(const FString& Parameters)
{
	const TCHAR* AmmoPath = TEXT("/Game/Item/BP_AmmoPickup.BP_AmmoPickup_C");
	const TCHAR* PotionPath = TEXT("/Game/Item/BP_HealthPickup.BP_HealthPickup_C");
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}

	// 탄창 가득(2발)이면 못 먹는다
	APickupBase* Ammo = TW.Spawn<APickupBase>(AmmoPath, FVector(1000, 0, TestZ));
	if (!TestNotNull(TEXT("탄약 아이템"), Ammo))
	{
		return false;
	}
	TestFalse(TEXT("탄 2발이면 못 먹는다"), Ammo->TryPickup(Player));

	// 1발이면 1발만 채운다
	Player->FireShotgun();
	TestEqual(TEXT("쏴서 1발"), Player->GetShotgunAmmo(), 1);
	TestTrue(TEXT("1발일 때 먹는다"), Ammo->TryPickup(Player));
	TestEqual(TEXT("1발 채워 2발"), Player->GetShotgunAmmo(), 2);
	TestFalse(TEXT("먹으면 사라진다"), IsValid(Ammo));

	// 재장전 중(0발)에 먹으면 재장전이 바로 끝난다
	TW.Advance(0.45f);
	Player->FireShotgun();
	TW.Advance(0.45f);
	Player->FireShotgun();
	TestEqual(TEXT("다 써서 0발"), Player->GetShotgunAmmo(), 0);
	TestTrue(TEXT("재장전 중"), Player->GetSkillCooldownRemaining(EPlayerSkill::Shotgun) > 4.f);
	APickupBase* Ammo2 = TW.Spawn<APickupBase>(AmmoPath, FVector(1000, 0, TestZ));
	TestTrue(TEXT("재장전 중에 먹는다"), Ammo2 && Ammo2->TryPickup(Player));
	TestEqual(TEXT("재장전 즉시 완료 (2발)"), Player->GetShotgunAmmo(), 2);

	// 자석: 받을 수 있으면 가까이(320 안) 있을 때 빨려 와서 먹힌다. 가득이면 끌려오지 않는다.
	APickupBase* Near = TW.Spawn<APickupBase>(AmmoPath, FVector(250, 0, TestZ));
	const FVector Start = Near->GetActorLocation();
	Near->UpdatePickup(0.1f);
	TestFalse(TEXT("탄 가득이면 끌려오지 않는다"), Near->IsBeingPulled());
	TestTrue(TEXT("제자리"), Near->GetActorLocation().Equals(Start, 0.1));
	TW.Advance(0.45f);
	Player->FireShotgun();
	Near->UpdatePickup(0.1f);
	TestTrue(TEXT("받을 수 있으면 끌려온다"), Near->IsBeingPulled());
	TestTrue(TEXT("플레이어 쪽으로 움직였다"), FVector::Dist2D(Near->GetActorLocation(), Player->GetActorLocation()) < 250.f);
	for (int32 i = 0; i < 30 && IsValid(Near); ++i)
	{
		Near->UpdatePickup(0.05f);
	}
	TestFalse(TEXT("끌려와서 먹혔다"), IsValid(Near));
	TestEqual(TEXT("탄이 찼다"), Player->GetShotgunAmmo(), 2);

	// 회복약도 같은 규칙 + 검은 외곽선
	APickupBase* Potion = TW.Spawn<APickupBase>(PotionPath, FVector(1000, 300, TestZ));
	if (TestNotNull(TEXT("회복약"), Potion))
	{
		TArray<UStaticMeshComponent*> Meshes;
		Potion->GetComponents<UStaticMeshComponent>(Meshes);
		const UStaticMeshComponent* Outline = nullptr;
		const UStaticMeshComponent* Item = nullptr;
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			Outline = Mesh->GetFName() == TEXT("OutlineMesh") ? Mesh : Outline;
			Item = Mesh->GetFName() == TEXT("ItemMesh") ? Mesh : Item;
		}
		TestTrue(TEXT("아이템 메시"), Item && Item->GetStaticMesh());
		TestTrue(TEXT("외곽선은 같은 메시를 조금 크게"), Outline && Item && Outline->GetStaticMesh() == Item->GetStaticMesh()
			&& Outline->GetRelativeScale3D().X > Item->GetRelativeScale3D().X);
		TestTrue(TEXT("외곽선 머티리얼"), Outline && Outline->GetMaterial(0) && Outline->GetMaterial(0)->GetName().Contains(TEXT("Outline")));
		TestFalse(TEXT("HP 가득이면 회복약은 못 먹는다"), Potion->TryPickup(Player));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownArtilleryTest, "TopDown.Content.EliteArtillery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownArtilleryTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	AEnemyBase* Artillery = TW.Spawn<AEnemyBase>(TEXT("/Game/Enemy/BP_EnemyArtillery.BP_EnemyArtillery_C"), FVector(1200, 0, TestZ),
		FRotator(0, 180, 0));
	AEnemyAIController* AI = Artillery ? Cast<AEnemyAIController>(Artillery->GetController()) : nullptr;
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("포격형 엘리트와 AI"), AI))
	{
		return false;
	}
	const UEnemyData* Data = Artillery->GetEnemyData();
	TestTrue(TEXT("멀리서 멈춘다 (사거리 1000 이상)"), Artillery->GetStopDistance() >= 900.f);

	// 1) 곡사 포탄: 떨어질 자리를 미리 표시하고, 비행 시간 뒤 원 안을 폭발
	AI->TickBehavior();
	TestEqual(TEXT("첫 패턴은 곡사 포탄"), static_cast<int32>(Artillery->GetCurrentPattern()), static_cast<int32>(EEnemyAttackPattern::Mortar));
	TW.Advance(Data->MortarWindup + 0.05f);
	AI->TickBehavior();
	TArray<AMortarShell*> Shells;
	for (TActorIterator<AMortarShell> It(TW.World); It; ++It)
	{
		Shells.Add(*It);
	}
	TestEqual(TEXT("포탄 수"), Shells.Num(), Data->MortarShellCount);
	int32 Telegraphs = 0;
	for (TActorIterator<AAreaIndicator> It(TW.World); It; ++It)
	{
		Telegraphs += (It->GetShape() == EAreaShape::Circle && It->GetMode() == EAreaIndicatorMode::Telegraph) ? 1 : 0;
	}
	TestEqual(TEXT("떨어질 자리마다 원형 예고"), Telegraphs, Data->MortarShellCount);
	TestEqual(TEXT("날아가는 동안은 맞지 않는다"), GetHealth(Player), 100.f);
	TW.Advance(Data->MortarFlightTime + 0.5f);
	for (AMortarShell* Shell : Shells)
	{
		if (IsValid(Shell))
		{
			Shell->UpdateFlight();
		}
	}
	TestEqual(TEXT("발밑에 떨어진 포탄에 맞는다 (뒤따른 포탄은 무적 시간)"), GetHealth(Player), 100.f - Data->MortarDamage);

	// 2) 스프링클러: 회전하며 여러 줄기로 탄을 뿌린다. 경직으로 끊을 수 있다.
	TW.Advance(Data->AttackCooldown + 0.05f);
	AI->TickBehavior();
	TestEqual(TEXT("둘째 패턴은 스프링클러"), static_cast<int32>(Artillery->GetCurrentPattern()), static_cast<int32>(EEnemyAttackPattern::Sprinkler));
	TW.Advance(Data->SprinklerWindup + 0.05f);
	AI->TickBehavior();
	TestTrue(TEXT("탄을 뿌리는 중"), Artillery->IsSprinkling());
	auto CountProjectiles = [&TW]()
	{
		int32 Count = 0;
		for (TActorIterator<AProjectile> It(TW.World); It; ++It)
		{
			++Count;
		}
		return Count;
	};
	const int32 FirstVolley = CountProjectiles();
	TestTrue(TEXT("한 번에 여러 줄기"), FirstVolley >= Data->SprinklerStreams);
	TW.Advance(0.5f);
	AI->TickBehavior();
	TestTrue(TEXT("시간이 지나며 계속 뿌린다"), CountProjectiles() > FirstVolley);
	TW.Advance(Data->SprinklerDuration);
	AI->TickBehavior();
	TestFalse(TEXT("정해진 시간 뒤 끝"), Artillery->IsSprinkling());

	// 3) 레이저: 준비 동안 방향 고정 + 바닥에 선 예고, 다 차면 선 위를 태운다
	TW.Advance(Data->AttackCooldown + 0.05f);
	AI->TickBehavior();
	TestEqual(TEXT("셋째 패턴은 레이저"), static_cast<int32>(Artillery->GetCurrentPattern()), static_cast<int32>(EEnemyAttackPattern::Laser));
	TestFalse(TEXT("레이저 준비 중에는 돌지 않는다"), Artillery->ShouldFaceTarget());
	TestTrue(TEXT("레이저 방향 = 플레이어 쪽(-X)"), Artillery->GetLaserDirection().Equals(FVector(-1, 0, 0), 0.01));
	const AAreaIndicator* LaserTelegraph = Artillery->GetTelegraph();
	TestTrue(TEXT("바닥에 선 예고"), LaserTelegraph && LaserTelegraph->GetShape() == EAreaShape::Rect);
	const float BeforeLaser = GetHealth(Player);
	TW.Advance(Data->LaserWindup + 0.05f);
	AI->TickBehavior();
	TestEqual(TEXT("선 위에 있으면 레이저에 맞는다"), GetHealth(Player), BeforeLaser - Data->LaserDamage);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownHitAndDashEffectsTest, "TopDown.Content.HitLeanAndEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownHitAndDashEffectsTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(250, 0, TestZ), FRotator(0, 180, 0));
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("적"), Enemy))
	{
		return false;
	}
	auto CountBursts = [&TW]()
	{
		int32 Count = 0;
		for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
		{
			++Count;
		}
		return Count;
	};
	UHitReactionComponent* Reaction = Enemy->FindComponentByClass<UHitReactionComponent>();
	USceneComponent* Body = nullptr;
	TArray<USceneComponent*> Components;
	Enemy->GetComponents<USceneComponent>(Components);
	for (USceneComponent* Component : Components)
	{
		Body = Component->GetFName() == TEXT("BodyMesh") ? Component : Body;
	}
	if (!TestNotNull(TEXT("피격 연출 컴포넌트"), Reaction) || !TestNotNull(TEXT("몸 메시"), Body))
	{
		return false;
	}
	const FTransform BodyRest = Body->GetRelativeTransform();

	// 1) 근접 1타로 맞힌다 → 맞은 지점에 이펙트, 몸이 맞은 방향(+X, 뒤)으로 휘청
	Player->MeleePressed();
	TW.Advance(0.02f);
	Player->MeleeReleased();
	TestTrue(TEXT("적이 맞았다"), GetHealth(Enemy) < Enemy->GetHealthComponent()->GetMaxHealth());
	TestEqual(TEXT("맞은 지점에 이펙트 하나"), CountBursts(), 1);
	for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
	{
		TestTrue(TEXT("이펙트에 파편이 있다"), It->GetParticleCount() > 0);
		TestTrue(TEXT("이펙트는 적의 앞면(플레이어 쪽)"), It->GetActorLocation().X < 250.f && It->GetActorLocation().X > 150.f);
	}
	TestTrue(TEXT("휘청 방향 = 맞은 방향(+X)"), Reaction->GetLeanDirection().Equals(FVector(1, 0, 0), 0.01));

	TW.Advance(0.05f);
	Reaction->ApplyLean();
	TestTrue(TEXT("곧바로 뒤로 젖혀진다"), Reaction->GetCurrentLeanAngle() > 8.f);
	TestTrue(TEXT("몸 메시 윗쪽이 +X로 기운다"), Body->GetUpVector().X > 0.1f);

	// 되튕기며 돌아온다
	TestTrue(TEXT("곡선: 중간에 살짝 앞으로 되튕김"), Reaction->GetLeanAngleAt(0.3f) < 0.f);
	TW.Advance(0.5f);
	Reaction->ApplyLean();
	TestEqual(TEXT("끝나면 0도"), Reaction->GetCurrentLeanAngle(), 0.f);
	TestTrue(TEXT("몸 메시가 원래 자세로"), Body->GetRelativeTransform().Equals(BodyRest, 0.01));

	// 2) 플레이어는 맞아도 휘청하지 않는다 (요청: 맞은 적만)
	UHitReactionComponent* PlayerReaction = Player->FindComponentByClass<UHitReactionComponent>();
	Damage(Player, 5.f, Enemy->GetController());
	TestTrue(TEXT("플레이어는 휘청 없음"), PlayerReaction && PlayerReaction->GetLeanDirection().IsNearlyZero());

	// 3) 대시: 출발 흙먼지 + 대시 중 바람 줄기
	TW.Advance(1.0f);
	const int32 Before = CountBursts();
	Player->Dash();
	TestTrue(TEXT("대시 시작에 흙먼지 + 첫 바람 줄기"), CountBursts() >= Before + 2);
	TW.Advance(0.1f);
	Player->Tick(0.01f);
	TestTrue(TEXT("대시하는 동안 바람 줄기가 더 생긴다"), CountBursts() >= Before + 3);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownBurningAmmoTest, "TopDown.Content.BurningAmmoAndDeathPop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownBurningAmmoTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	ATopDownGameMode* GameMode = TW.World->GetAuthGameMode<ATopDownGameMode>();
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("GameMode"), GameMode))
	{
		return false;
	}

	// 1) GameMode의 탄약 드롭: 불타는 탄약이 나오면 불타는 탄약 BP
	APickupBase* Normal = GameMode->SpawnAmmoPickupAt(FVector(1500, 0, TestZ), false);
	APickupBase* Burning = GameMode->SpawnAmmoPickupAt(FVector(1500, 300, TestZ), true);
	const AAmmoPickup* NormalAmmo = Cast<AAmmoPickup>(Normal);
	const AAmmoPickup* BurningAmmo = Cast<AAmmoPickup>(Burning);
	if (!TestNotNull(TEXT("일반 탄약"), NormalAmmo) || !TestNotNull(TEXT("불타는 탄약"), BurningAmmo))
	{
		return false;
	}
	TestFalse(TEXT("일반 탄약은 불타지 않음"), NormalAmmo->IsBurning());
	TestTrue(TEXT("불타는 탄약"), BurningAmmo->IsBurning());

	// 2) 탄창이 가득해도 불타는 탄약은 먹는다 → 8초 동안 재장전 없이 쏜다
	TestFalse(TEXT("가득이면 일반 탄약은 못 먹음"), Normal->TryPickup(Player));
	TestTrue(TEXT("가득이어도 불타는 탄약은 먹음"), Burning->TryPickup(Player));
	TestTrue(TEXT("불타는 중"), Player->IsShotgunBurning());
	Player->Tick(0.01f);
	TestTrue(TEXT("장작 타는 소리"), Player->IsShotgunBurnSoundActive());
	for (int32 Shot = 0; Shot < 5; ++Shot)
	{
		Player->FireShotgun();
		TW.Advance(0.45f);
	}
	TestEqual(TEXT("5번 쏴도 탄이 줄지 않음"), Player->GetShotgunAmmo(), 2);
	TestTrue(TEXT("재장전 없음 (쿨타임 = 연사 간격)"), Player->GetSkillCooldownRemaining(EPlayerSkill::Shotgun) <= 0.45f);
	// 2.25초 지남 → 남은 비율 (8 - 2.25) / 8 = 0.72
	TestTrue(TEXT("남은 시간 비율이 줄어든다"), Player->GetShotgunBurnRatio() < 0.8f && Player->GetShotgunBurnRatio() > 0.6f);

	// 3) 시간이 지나면 끝나고 평소처럼 탄이 준다
	TW.Advance(6.0f);
	Player->Tick(0.01f);
	TestFalse(TEXT("8초 뒤 끝"), Player->IsShotgunBurning());
	TestFalse(TEXT("소리도 끝"), Player->IsShotgunBurnSoundActive());
	Player->FireShotgun();
	TestEqual(TEXT("끝나면 다시 탄이 준다"), Player->GetShotgunAmmo(), 1);

	// 4) 사망 팝: 적이 죽으면 GameMode가 그 적 색의 큐브 조각을 터뜨리고 몸을 숨긴다
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(800, 800, TestZ));
	GameMode->RegisterEnemy(Enemy);
	auto CountPops = [&TW](const FLinearColor& Color)
	{
		int32 Count = 0;
		for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
		{
			Count += It->GetColor().Equals(Color, 0.001f) ? 1 : 0;
		}
		return Count;
	};
	const FLinearColor DeathColor = Enemy->GetEnemyData()->DeathColor;
	Damage(Enemy, 9999.f, nullptr);
	TestEqual(TEXT("죽으면 몸 색 조각 팝 하나 (누가 죽였든)"), CountPops(DeathColor), 1);
	for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
	{
		if (It->GetColor().Equals(DeathColor, 0.001f))
		{
			TestTrue(TEXT("미리 정한 크기 목록만큼 여러 조각"), It->GetParticleCount() >= 8);
		}
	}
	TestTrue(TEXT("몸은 숨긴다"), Enemy->IsHidden());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownSwordTrailRunTest, "TopDown.Content.SwordTrailAndRunPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownSwordTrailRunTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}
	auto TickFor = [&](float Seconds)
	{
		for (float T = 0.f; T < Seconds; T += 0.02f)
		{
			TW.Advance(0.02f);
			Player->Tick(0.02f);
		}
	};

	// 1) 콤보 1타를 휘두르면 칼날이 지나간 자리에 궤적이 남고, 잠시 뒤 사라진다
	TestEqual(TEXT("처음엔 궤적 없음"), Player->GetSwordTrailPointCount(), 0);
	Player->MeleePressed();
	TW.Advance(0.02f);
	Player->MeleeReleased();
	TickFor(0.1f);
	AddInfo(FString::Printf(TEXT("궤적 점 %d개"), Player->GetSwordTrailPointCount()));
	TestTrue(TEXT("휘두르는 동안 칼끝 궤적"), Player->GetSwordTrailPointCount() >= 5);
	TickFor(0.8f);
	TestEqual(TEXT("끝나면 궤적이 사라진다"), Player->GetSwordTrailPointCount(), 0);

	// 2) 달리면 이동 방향으로 몸이 기울고, 검을 끌어 칼끝이 바닥에 닿으며 불똥이 튄다
	auto CountBursts = [&TW]()
	{
		int32 Count = 0;
		for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
		{
			++Count;
		}
		return Count;
	};
	const int32 BurstsBefore = CountBursts();
	Player->GetCharacterMovement()->Velocity = FVector(0.f, Player->GetCharacterMovement()->MaxWalkSpeed, 0.f); // +Y로 달림
	TickFor(0.6f);
	TestTrue(TEXT("달리면 몸이 기운다"), Player->GetRunLeanAngle() > 5.f);
	USceneComponent* VisualPivot = nullptr;
	TArray<USceneComponent*> Components;
	Player->GetComponents<USceneComponent>(Components);
	for (USceneComponent* Component : Components)
	{
		VisualPivot = Component->GetFName() == TEXT("VisualPivot") ? Component : VisualPivot;
	}
	TestTrue(TEXT("윗몸이 이동 방향(+Y)으로 기운다"), VisualPivot && VisualPivot->GetUpVector().Y > 0.05f);
	TestTrue(TEXT("검을 끈다"), Player->GetSwordDragAlpha() > 0.8f);
	TestTrue(TEXT("검 끝을 아래로 내린다"), Player->GetWeaponPitch() < -5.f);
	const float FeetZ = Player->GetActorLocation().Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TestEqual(TEXT("칼끝이 바닥에 닿는다"), static_cast<float>(Player->GetSwordTipLocation().Z), FeetZ, 15.f);
	TestTrue(TEXT("칼끝이 이동 반대쪽(-Y)에 있다"), Player->GetSwordTipLocation().Y < Player->GetActorLocation().Y);
	TestTrue(TEXT("칼끝에서 불똥이 튄다"), CountBursts() > BurstsBefore);

	// 3) 멈추면 몸이 서고 검을 든다
	Player->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	TickFor(0.8f);
	TestTrue(TEXT("멈추면 몸이 선다"), Player->GetRunLeanAngle() < 1.f);
	TestTrue(TEXT("멈추면 검을 든다"), Player->GetSwordDragAlpha() < 0.1f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownUltimateTest, "TopDown.Content.Ultimate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownUltimateTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	ATopDownGameMode* GameMode = TW.World->GetAuthGameMode<ATopDownGameMode>();
	UUltimateComponent* Ultimate = Player ? Player->GetUltimate() : nullptr;
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("필살기 컴포넌트"), Ultimate) || !TestNotNull(TEXT("GameMode"), GameMode))
	{
		return false;
	}

	// 1) 게이지: 처음엔 비어 있고, 플레이어가 적을 처치하면 적 데이터의 점수만큼 찬다
	TestFalse(TEXT("처음엔 쓸 수 없음"), Player->UseUltimate());
	AEnemyBase* Victim = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(-1500, 1500, TestZ));
	GameMode->RegisterEnemy(Victim);
	Damage(Victim, 9999.f, Player->GetController());
	TestEqual(TEXT("근거리 처치 = 1점"), Ultimate->GetChargeRatio(), Victim->GetEnemyData()->UltimateCharge / Ultimate->GetChargeRequired(), 0.001f);

	// HUD ViewModel이 게이지와 준비 상태를 반영하고, 위젯의 심장 박동 곡선은 "두-근"
	UHUDViewModel* ViewModel = NewObject<UHUDViewModel>();
	ViewModel->UpdateCooldowns(Player);
	TestTrue(TEXT("ViewModel 게이지"), ViewModel->GetUltimateRatio() > 0.f && !ViewModel->IsUltimateReady());
	const UHUDWidget* HudDefaults = GetDefault<UHUDWidget>();
	TestTrue(TEXT("박동: 처음 크게"), HudDefaults->HeartbeatAt(0.04f) > 0.9f);
	TestTrue(TEXT("박동: 잠깐 줄었다가"), HudDefaults->HeartbeatAt(0.2f) < 0.3f);
	TestTrue(TEXT("박동: 두 번째 작은 박동"), HudDefaults->HeartbeatAt(0.26f) > 0.4f);
	TestTrue(TEXT("박동: 다음 박동까지 쉼"), HudDefaults->HeartbeatAt(0.7f) < 0.05f);

	Ultimate->AddCharge(Ultimate->GetChargeRequired());
	ViewModel->UpdateCooldowns(Player);
	TestTrue(TEXT("가득 차면 준비"), Ultimate->IsReady() && ViewModel->IsUltimateReady());

	// 2) 대상: 찌르기 선 위 두 명(가까움, 화면 밖 멀리), 찌르기 폭 밖이지만 풍압 폭 안 한 명, 둘 다 밖 한 명
	auto SpawnTough = [&](const FVector& Location)
	{
		AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, Location, FRotator(0, 180, 0));
		if (Enemy)
		{
			Enemy->GetHealthComponent()->InitializeHealth(1000.f);
		}
		return Enemy;
	};
	AEnemyBase* OnLine = SpawnTough(FVector(1500, 0, TestZ));
	AEnemyBase* FarOnLine = SpawnTough(FVector(3800, 60, TestZ));
	AEnemyBase* WindOnly = SpawnTough(FVector(800, 220, TestZ));
	AEnemyBase* Outside = SpawnTough(FVector(800, 700, TestZ));
	if (!OnLine || !FarOnLine || !WindOnly || !Outside)
	{
		return false;
	}

	// 3) R: 커서(+X) 방향으로 기 모으기 시작. 캐릭터는 그쪽을 보고, 움직이지 못하고, 맞지 않는다.
	Player->SetCursorTarget(FVector(1000, 0, TestZ));
	TestTrue(TEXT("필살기 시작"), Player->UseUltimate());
	TestEqual(TEXT("기 모으기"), static_cast<int32>(Ultimate->GetPhase()), static_cast<int32>(EUltimatePhase::Charging));
	TestFalse(TEXT("게이지를 다 쓴다"), Ultimate->IsReady());
	TestTrue(TEXT("커서 방향을 본다"), Player->GetActorForwardVector().Equals(FVector(1, 0, 0), 0.01));
	TestFalse(TEXT("연출 중 다른 행동 불가"), Player->CanAct());
	TestTrue(TEXT("연출 중 무적"), Player->GetHealthComponent()->IsInvincible());
	auto Step = [&](float Seconds)
	{
		for (float T = 0.f; T < Seconds - KINDA_SMALL_NUMBER; T += 0.05f)
		{
			TW.Advance(0.05f);
			Ultimate->Update(0.05f);
			Player->Tick(0.0f);
		}
	};
	// 처음 1초 동안은 커서를 따라 방향을 바꿀 수 있다
	Step(0.1f);
	Player->SetCursorTarget(FVector(0, 1000, TestZ));
	Step(0.1f);
	TestTrue(TEXT("처음 1초: 커서(+Y)를 따라 돈다"), Player->GetActorForwardVector().Equals(FVector(0, 1, 0), 0.01)
		&& Ultimate->GetAimDirection().Equals(FVector(0, 1, 0), 0.01));
	Player->SetCursorTarget(FVector(1000, 0, TestZ));
	Step(0.8f);
	TestTrue(TEXT("다시 +X로"), Player->GetActorForwardVector().Equals(FVector(1, 0, 0), 0.01));
	TestTrue(TEXT("필살기 중 카메라를 멀리 뺀다 (와이드)"), Ultimate->GetArmLengthScale() > 1.3f);
	Player->SetCursorTarget(FVector(0, -1000, TestZ));
	TestTrue(TEXT("기 모으는 동안 게임 소리가 줄어든다"), Ultimate->GetDuckVolume() < 0.8f && Ultimate->GetDuckVolume() > 0.05f);
	TestTrue(TEXT("밝은 띠가 좁아지는 중 (외곽부터 어두워짐)"), Ultimate->GetCurrentBandWidth() < 1.f && Ultimate->GetCurrentBandWidth() > 0.2f);
	TestTrue(TEXT("옥스 자세: 검 축이 머리 옆으로 올라간다"), Ultimate->GetWeaponOffset().Z > 40.f && Ultimate->GetWeaponOffset().Y > 20.f);
	TestTrue(TEXT("옥스 자세: 칼끝이 조준 방향, 살짝 아래"), FMath::IsNearlyEqual(Player->GetWeaponYaw(), 0.f, 1.f) && Player->GetWeaponPitch() < -5.f);
	TestTrue(TEXT("카메라가 조준 방향으로 옮겨 간다"), Ultimate->GetCameraOffset().X > 200.f);
	TestTrue(TEXT("화면 연출이 켜진다"), Ultimate->GetFocusWeight() > 0.5f);
	TestTrue(TEXT("검으로 별빛이 모인다"), Ultimate->AreMotesVisible());
	const int32 InfallMid = Ultimate->GetVisibleInfallCount();
	TestTrue(TEXT("블랙홀처럼 빨려 드는 줄기"), InfallMid > 0);
	TestEqual(TEXT("기 모으는 동안은 데미지 없음"), GetHealth(OnLine), 1000.f);

	// 찌르기 직전: 진공(무음), 칼날 방향 띠만 남음, "파칭"
	Step(0.9f);
	TestEqual(TEXT("아직 기 모으는 중"), static_cast<int32>(Ultimate->GetPhase()), static_cast<int32>(EUltimatePhase::Charging));
	TestTrue(TEXT("찌르기 직전은 무음(진공)"), Ultimate->GetDuckVolume() < 0.05f);
	TestTrue(TEXT("밝은 띠가 칼날 방향으로 좁아짐"), Ultimate->GetCurrentBandWidth() < 0.15f);
	TestTrue(TEXT("찌르기 직전 칼끝 번쩍임(파칭)"), Ultimate->HasGlinted());
	TestTrue(TEXT("기가 찰수록 빨려 드는 줄기가 많아진다"), Ultimate->GetVisibleInfallCount() > InfallMid);
	TestTrue(TEXT("1초가 지나면 커서(-Y)를 움직여도 방향 고정 (+X)"), Player->GetActorForwardVector().Equals(FVector(1, 0, 0), 0.01));
	TestEqual(TEXT("찌르기 전에는 데미지 없음"), GetHealth(OnLine), 1000.f);

	// 4) 2초: 화면 밖까지 닿는 찌르기 (좁은 직선)
	Step(0.15f);
	TestEqual(TEXT("찌르기 뒤"), static_cast<int32>(Ultimate->GetPhase()), static_cast<int32>(EUltimatePhase::Released));
	TestEqual(TEXT("찌르기: 선 위 가까운 적"), GetHealth(OnLine), 850.f);
	TestEqual(TEXT("찌르기: 화면 밖(3800) 적도"), GetHealth(FarOnLine), 850.f);
	TestEqual(TEXT("찌르기는 좁다: 옆 220은 안 맞음"), GetHealth(WindOnly), 1000.f);
	int32 Thrusts = 0;
	for (TActorIterator<AUltimateThrust> It(TW.World); It; ++It)
	{
		++Thrusts;
		TestTrue(TEXT("광선을 감싸는 소닉붐 고리"), It->GetRingCubeCount() > 0);
	}
	TestTrue(TEXT("진공참 효과"), Thrusts >= 1);
	TestFalse(TEXT("찌르면 별빛은 사라진다"), Ultimate->AreMotesVisible());
	TestTrue(TEXT("찌르며 앞으로 내지른다"), Ultimate->GetWeaponOffset().X > 50.f);
	TestTrue(TEXT("찌르기와 함께 소리가 돌아오기 시작"), Ultimate->GetDuckVolume() < 0.5f);

	// 5) 0.5초 뒤: 강력한 풍압 (넓은 직선, 후속타)
	Step(0.55f);
	TestEqual(TEXT("풍압: 선 위 적에게 후속타"), GetHealth(OnLine), 770.f);
	TestTrue(TEXT("찌른 뒤 화면 연출은 빠르게 걷힌다 (회색 띠가 남지 않음)"), Ultimate->GetFocusWeight() < 0.05f);
	TestEqual(TEXT("풍압: 옆 220도 맞음"), GetHealth(WindOnly), 920.f);
	TestEqual(TEXT("풍압 폭 밖(700)은 안 맞음"), GetHealth(Outside), 1000.f);

	// 6) 여파 (풍압 0.35초 뒤): 넓게 휩쓰는 바람과 충격파, 날아가는 파편, 파인 바닥 잔상
	Step(0.3f);
	TestTrue(TEXT("여파가 일어났다"), Ultimate->HasAftermathHappened());
	TestEqual(TEXT("여파: 선 위 적"), GetHealth(OnLine), 730.f);
	TestEqual(TEXT("여파: 옆 220 적도 (폭 650)"), GetHealth(WindOnly), 880.f);
	int32 ScarCount = 0;
	for (TActorIterator<AGroundScar> It(TW.World); It; ++It)
	{
		++ScarCount;
		It->Advance(0.1f);
		TestTrue(TEXT("바닥이 파인 잔상이 보인다"), It->GetOpacity() > 0.5f);
	}
	TestEqual(TEXT("파인 바닥 잔상 하나"), ScarCount, 1);
	int32 Debris = 0;
	for (TActorIterator<AMeshBurst> It(TW.World); It; ++It)
	{
		Debris += It->GetClass()->GetName().Contains(TEXT("Debris")) ? 1 : 0;
	}
	TestTrue(TEXT("돌·흙 파편이 날아간다"), Debris >= 3);
	TestTrue(TEXT("여파 때까지 와이드 유지"), Ultimate->GetArmLengthScale() > 1.3f);

	// 7) 원래 상태로 (카메라는 여파가 끝난 뒤 천천히)
	Step(1.5f);
	TestEqual(TEXT("끝나면 대기"), static_cast<int32>(Ultimate->GetPhase()), static_cast<int32>(EUltimatePhase::Idle));
	TestTrue(TEXT("다시 행동 가능"), Player->CanAct());
	TestTrue(TEXT("카메라가 돌아온다"), Ultimate->GetCameraOffset().Size() < 150.f);
	TestTrue(TEXT("화면 연출이 꺼진다"), Ultimate->GetFocusWeight() < 0.2f);
	TestEqual(TEXT("소리가 원래대로"), Ultimate->GetDuckVolume(), 1.f);
	TestFalse(TEXT("게이지를 다시 채워야 한다"), Player->UseUltimate());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownAttackFacingTest, "TopDown.Content.AttackFacesCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownAttackFacingTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}
	UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
	TestTrue(TEXT("평소에는 이동 방향을 본다"), Movement->bOrientRotationToMovement);

	// 콤보: 커서(+Y) 쪽으로 돌아서 벤다. 적이 그쪽에 있으면 맞는다.
	AActor* Dummy = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(0, 250, TestZ));
	Player->SetCursorTarget(FVector(0, 1000, TestZ));
	Player->MeleePressed();
	TW.Advance(0.02f);
	Player->MeleeReleased();
	TestTrue(TEXT("콤보: 커서 쪽을 본다"), Player->GetActorForwardVector().Equals(FVector(0, 1, 0), 0.01));
	TestTrue(TEXT("콤보: 커서 쪽 적이 맞는다"), GetHealth(Dummy) < 100.f);
	TestFalse(TEXT("공격 직후에는 이동 방향으로 돌지 않는다"), Movement->bOrientRotationToMovement);

	// 샷건: 커서(-X) 쪽으로 쏜다
	Player->SetCursorTarget(FVector(-1000, 0, TestZ));
	Player->FireShotgun();
	TestTrue(TEXT("샷건: 커서 쪽을 본다"), Player->GetActorForwardVector().Equals(FVector(-1, 0, 0), 0.01));

	// 잠시 뒤에는 다시 이동 방향을 본다
	TW.Advance(0.5f);
	Player->Tick(0.01f);
	TestTrue(TEXT("잠시 뒤 다시 이동 방향"), Movement->bOrientRotationToMovement);

	// 차징: 누르고 있는 동안 커서를 따라 돌고, 떼면 그 방향으로 내려찍는다
	TW.Advance(1.0f);
	Player->MeleePressed();
	TW.Advance(0.3f);
	Player->SetCursorTarget(FVector(0, -1000, TestZ));
	Player->Tick(0.01f);
	TestTrue(TEXT("차징 중 커서를 따라 돈다"), Player->GetActorForwardVector().Equals(FVector(0, -1, 0), 0.01));
	TestFalse(TEXT("차징 중에는 이동 방향으로 돌지 않는다"), Movement->bOrientRotationToMovement);
	TW.Advance(0.5f);
	Player->MeleeReleased();
	TestEqual(TEXT("차징 공격"), static_cast<int32>(Player->GetLastMeleeAttack()), static_cast<int32>(EMeleeAttackKind::Charged));
	TestTrue(TEXT("차징 공격도 커서 쪽"), Player->GetActorForwardVector().Equals(FVector(0, -1, 0), 0.01));
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownGroundDecoratorTest, "TopDown.Content.GroundDecorator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownGroundDecoratorTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	AGroundDecorator* Deco = TW.Spawn<AGroundDecorator>(TEXT("/Game/Game/BP_GroundDecorator.BP_GroundDecorator_C"), FVector::ZeroVector);
	if (!TestNotNull(TEXT("장식 액터"), Deco))
	{
		return false;
	}
	const int32 Grass = Deco->GetGrassInstanceCount();
	const int32 Flowers = Deco->GetFlowerInstanceCount();
	AddInfo(FString::Printf(TEXT("잔디 잎 %d, 꽃 %d"), Grass, Flowers));
	TestTrue(TEXT("잔디가 깔린다"), Grass > 1000);
	TestTrue(TEXT("꽃이 핀다"), Flowers > 100);

	// 고정 시드: 다시 만들어도 같은 수 (에디터와 게임에서 같은 배치)
	Deco->Regenerate();
	TestEqual(TEXT("다시 만들어도 잔디 수 같음"), Deco->GetGrassInstanceCount(), Grass);
	TestEqual(TEXT("다시 만들어도 꽃 수 같음"), Deco->GetFlowerInstanceCount(), Flowers);

	// 벽 너머 숲: 벽선의 덤불 울타리, 바깥의 고목 (모두 벽 바깥에만)
	TestTrue(TEXT("덤불 울타리"), Deco->GetHedgeInstanceCount() > 1000);
	TestTrue(TEXT("고목 100그루 이상"), Deco->GetTreeInstanceCount() >= 100);
	TArray<UInstancedStaticMeshComponent*> Layers;
	Deco->GetComponents<UInstancedStaticMeshComponent>(Layers);
	for (const UInstancedStaticMeshComponent* Layer : Layers)
	{
		TestNotNull(*FString::Printf(TEXT("%s 메시 지정"), *Layer->GetName()), Layer->GetStaticMesh().Get());
		if (Layer->GetFName() != TEXT("Trees") && Layer->GetFName() != TEXT("HedgeDark") && Layer->GetFName() != TEXT("HedgeLight"))
		{
			continue;
		}
		int32 Inside = 0;
		for (int32 i = 0; i < Layer->GetInstanceCount(); ++i)
		{
			FTransform Instance;
			Layer->GetInstanceTransform(i, Instance, false);
			// 덤불 블록은 반 크기만큼 안쪽으로 걸칠 수 있다 (벽 안쪽 면 4000보다 바깥에 놓여야 한다)
			Inside += (FMath::Abs(Instance.GetLocation().X) < 4000.f && FMath::Abs(Instance.GetLocation().Y) < 4000.f) ? 1 : 0;
		}
		TestEqual(*FString::Printf(TEXT("%s는 아레나 안에 없음"), *Layer->GetName()), Inside, 0);
	}

	// 보여 주기 전용: 충돌이 없어야 이동·투사체·스폰 바닥 검사에 끼어들지 않는다
	TArray<UPrimitiveComponent*> Prims;
	Deco->GetComponents<UPrimitiveComponent>(Prims);
	for (const UPrimitiveComponent* Prim : Prims)
	{
		TestEqual(*FString::Printf(TEXT("%s 충돌 없음"), *Prim->GetName()), static_cast<int32>(Prim->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::NoCollision));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
