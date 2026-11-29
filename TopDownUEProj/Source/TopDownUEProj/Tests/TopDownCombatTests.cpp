// 전투 핵심 로직 자동화 테스트 (Session Frontend 또는 MCP AutomationTestToolset에서 "TopDown." 으로 실행)
//
// 왜 자동화 테스트인가:
//   PIE에서 MCP로 마우스/키 입력을 흉내 내면 게임 입력까지 전달되지 않는다.
//   그래서 테스트 전용 월드를 만들고 행동 함수를 직접 호출해서 판정 로직을 검증한다.
//   입력 장치와 상관없이 "누가 맞고, 얼마나 깎이는가"를 확인할 수 있고, 회귀 테스트로 계속 쓸 수 있다.
//
// WITH_DEV_AUTOMATION_TESTS로 감싸므로 Shipping 빌드에는 포함되지 않는다.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerCharacter.h"
#include "Character/TopDownCharacterBase.h"
#include "Combat/HealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"
#include "Game/TopDownGameMode.h"
#include "Game/TopDownGameState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"

#include "Tests/TopDownTestHelpers.h"

using namespace TopDownTests;

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownMeleeTest, "TopDown.Player.MeleeHalfEllipse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownMeleeTest::RunTest(const FString& Parameters)
{
	// 기본값: 근접 데미지 20, 앞 반지름 400, 좌우 반지름 200, 쿨다운 0.4초.
	// 판정은 대상 캡슐 반지름(34)만큼 늘린 타원이므로 실제 기준은 앞 434, 좌우 234다.
	// 위치는 "원형이었다면 결과가 달라지는" 곳을 골랐다.
	FScopedTestWorld TW;
	APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, FVector(0, 0, TestZ));
	AActor* Front = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(150, 0, TestZ));
	AActor* Behind = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(-150, 0, TestZ));
	// 앞으로 420: 반지름 200 원이었다면 빗나가지만, 긴 축(434) 안이라 맞는다
	AActor* FarForward = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(420, 0, TestZ));
	// 앞으로 500: 긴 축 밖
	AActor* OutOfRange = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(500, 0, TestZ));
	// (250, 220): 거리 333이라 반지름 434 원이었다면 맞지만, 타원 밖이다 → (250/434)^2 + (220/234)^2 = 1.22
	AActor* DiagonalOut = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(250, 220, TestZ));
	// (0, 200) 바로 옆: 짧은 축(234) 안이라 맞는다
	AActor* SideIn = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(10, -200, TestZ));
	if (!TestNotNull(TEXT("플레이어 스폰"), Player) || !TestNotNull(TEXT("더미 스폰"), Front))
	{
		return false;
	}

	Player->MeleeAttack();
	TestEqual(TEXT("정면 가까운 대상은 맞는다"), GetHealth(Front), 80.f);
	TestEqual(TEXT("뒤쪽 대상은 반타원 밖이라 맞지 않는다"), GetHealth(Behind), 100.f);
	TestEqual(TEXT("앞으로 멀리(420) 있어도 긴 축 안이면 맞는다"), GetHealth(FarForward), 80.f);
	TestEqual(TEXT("긴 축 밖(500)은 맞지 않는다"), GetHealth(OutOfRange), 100.f);
	TestEqual(TEXT("대각선(250,220)은 타원 밖이라 맞지 않는다"), GetHealth(DiagonalOut), 100.f);
	TestEqual(TEXT("바로 옆(짧은 축 안)은 맞는다"), GetHealth(SideIn), 80.f);

	// 쿨다운 중 재공격은 무시된다
	Player->MeleeAttack();
	TestEqual(TEXT("쿨다운 중에는 다시 때리지 않는다"), GetHealth(Front), 80.f);

	// 뒤를 조준하면 이번에는 뒤쪽 대상만 맞는다
	TW.Advance(0.5f);
	Player->AimAt(Behind->GetActorLocation());
	Player->MeleeAttack();
	TestEqual(TEXT("조준을 돌리면 뒤쪽 대상이 맞는다"), GetHealth(Behind), 80.f);
	TestEqual(TEXT("조준을 돌린 뒤 앞쪽 대상은 맞지 않는다"), GetHealth(Front), 80.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownShotgunTest, "TopDown.Player.ShotgunSpread",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownShotgunTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, FVector(0, 0, TestZ));
	AActor* Near = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(200, 0, TestZ));
	AActor* Outside = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(200, 300, TestZ));
	if (!TestNotNull(TEXT("플레이어 스폰"), Player) || !TestNotNull(TEXT("더미 스폰"), Near))
	{
		return false;
	}

	// 기본값: 7발, 발당 12, 부채꼴 40도. 탄은 캡슐 앞(x=34)에서 출발하고 맞는 폭은 캡슐 34 + 탄 반지름 10 = 44cm다.
	// 200cm 대상까지 166cm: 0도, ±6.67도(옆 19cm), ±13.3도(옆 38cm)의 5발이 맞고, ±20도(57cm)는 빗나간다.
	// 폭발은 직접 맞은 대상을 빼므로 Near에는 탄 데미지만 들어간다.
	Player->FireShotgun();
	StepPellets(TW, 0.2f);
	TestEqual(TEXT("가까운 대상은 5발(12 x 5 = 60)을 맞는다"), GetHealth(Near), 40.f);
	TestEqual(TEXT("부채꼴 밖 대상은 맞지 않는다"), GetHealth(Outside), 100.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownHealthTest, "TopDown.Combat.HealthInvincibilityAndDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownHealthTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, FVector(0, 0, TestZ));
	ATopDownCharacterBase* Dummy = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(500, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어 스폰"), Player) || !TestNotNull(TEXT("더미 스폰"), Dummy))
	{
		return false;
	}

	// 플레이어: BP에서 무적 시간 0.5초
	Damage(Player, 10.f);
	Damage(Player, 10.f);
	TestEqual(TEXT("무적 시간 중 두 번째 피격은 무시된다"), GetHealth(Player), 90.f);
	TW.Advance(0.6f);
	Damage(Player, 10.f);
	TestEqual(TEXT("무적 시간이 끝나면 다시 맞는다"), GetHealth(Player), 80.f);

	// 회복: 최대 HP를 넘지 않고, 실제 회복량을 돌려준다
	UHealthComponent* PlayerHealth = Player->GetHealthComponent();
	TestEqual(TEXT("회복량은 최대 HP까지만"), PlayerHealth->Heal(50.f), 20.f);
	TestEqual(TEXT("가득 찬 상태에서 회복하면 0"), PlayerHealth->Heal(10.f), 0.f);

	// 더미: 무적 시간 0 → 연속 피격이 모두 들어간다 (산탄이 발마다 들어가는 전제)
	Damage(Dummy, 5.f);
	Damage(Dummy, 5.f);
	TestEqual(TEXT("무적 시간이 0이면 연속 피격이 모두 들어간다"), GetHealth(Dummy), 90.f);

	// 사망: HP는 0에서 멈추고, 캡슐 충돌이 꺼지고, 이후 공격과 회복은 무시된다
	Damage(Dummy, 999.f);
	UHealthComponent* DummyHealth = Dummy->GetHealthComponent();
	TestTrue(TEXT("치명타 후 사망 상태"), DummyHealth->IsDead());
	TestEqual(TEXT("HP는 0 아래로 내려가지 않는다"), DummyHealth->GetHealth(), 0.f);
	TestEqual(TEXT("사망하면 캡슐 충돌이 꺼진다"),
		static_cast<int32>(Dummy->GetCapsuleComponent()->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::NoCollision));
	TestEqual(TEXT("사망 후 회복은 무시된다"), DummyHealth->Heal(10.f), 0.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownDashTest, "TopDown.Player.Dash",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownDashTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, FVector(0, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어 스폰"), Player))
	{
		return false;
	}

	// 검증 범위: 대시가 "올바른 루트 모션을 거는지"와 대시 상태/쿨다운까지만 본다.
	// 실제 이동 거리는 검증하지 않는다. 이 테스트 월드에서는 첫 프레임 이후 CharacterMovement의
	// 이동 처리가 돌지 않아서(루트 모션 경과 시간이 멈춤) 거리를 잴 수 없었다. 이동 자체는 엔진이 담당하므로
	// 대시 거리와 손맛은 플레이 테스트에서 확인한다.
	UCharacterMovementComponent* Movement = Player->GetCharacterMovement();

	// 기본값: 거리 600, 시간 0.25초, 기본 속도 곡선. 입력이 없으므로 바라보는 방향(+X)으로 대시한다.
	Player->Dash();
	TestTrue(TEXT("대시 직후 IsDashing"), Player->IsDashing());

	const TSharedPtr<FRootMotionSource> Source = Movement->GetRootMotionSource(TEXT("PlayerDash"));
	if (TestTrue(TEXT("대시 루트 모션이 걸린다"), Source.IsValid()))
	{
		const FRootMotionSource_ConstantForce* Force = static_cast<const FRootMotionSource_ConstantForce*>(Source.Get());
		TestTrue(TEXT("대시 방향은 +X"), Force->Force.GetSafeNormal().Equals(FVector::ForwardVector, 0.001f));
		TestEqual(TEXT("대시 시간 0.25초"), Force->Duration, 0.25f);
		TestTrue(TEXT("Override 모드 (이동 입력과 섞이지 않음)"), Force->AccumulateMode == ERootMotionAccumulateMode::Override);
		TestTrue(TEXT("끝나면 걷기 속도로 잘림"), Force->FinishVelocityParams.Mode == ERootMotionFinishVelocityMode::ClampVelocity);

		const UCurveFloat* Curve = Force->StrengthOverTime;
		if (TestNotNull(TEXT("속도 곡선이 걸린다"), Curve))
		{
			// 엔진이 적용하는 방식 그대로 거리를 다시 계산한다: 최고 속도 x 시간 x 곡선(진행도)를 적분
			// (캐릭터 코드의 계산과 독립적으로 검증하기 위해 여기서 따로 적분한다)
			constexpr int32 Steps = 1000;
			float Distance = 0.f;
			float MinValue = TNumericLimits<float>::Max();
			for (int32 i = 0; i < Steps; ++i)
			{
				const float Value = Curve->GetFloatValue((i + 0.5f) / Steps);
				MinValue = FMath::Min(MinValue, Value);
				Distance += Force->Force.Size() * Value * (Force->Duration / Steps);
			}
			AddInfo(FString::Printf(TEXT("최고 속도 %.0f cm/s, 예상 거리 %.1f cm"), Force->Force.Size(), Distance));
			TestEqual(TEXT("예상 대시 거리 600cm (±5)"), Distance, 600.f, 5.f);
			TestTrue(TEXT("곡선이 0 아래로 내려가지 않는다 (뒤로 밀리지 않음)"), MinValue >= 0.f);
			TestTrue(TEXT("급가속: 출발 직후 속도가 최고 속도의 절반 이상"), Curve->GetFloatValue(0.02f) >= 0.5f);
			TestTrue(TEXT("급감속: 끝부분 속도가 최고 속도의 10% 이하"), Curve->GetFloatValue(0.95f) <= 0.1f);
		}
	}

	// 대시 시간(0.25초)이 지나면 대시 상태가 꺼진다. 쿨다운(0.6초)은 아직 남아 있다.
	TW.Advance(0.3f);
	TestFalse(TEXT("대시 시간이 지나면 IsDashing이 꺼진다"), Player->IsDashing());

	Player->Dash();
	TestFalse(TEXT("쿨다운 중에는 다시 대시하지 않는다"), Player->IsDashing());

	TW.Advance(0.4f);
	Player->Dash();
	TestTrue(TEXT("쿨다운이 끝나면 다시 대시한다"), Player->IsDashing());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownGameRuleTest, "TopDown.Game.KillCountAndGameOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownGameRuleTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;

	// 프로젝트 기본 GameMode(BP_TopDownGameMode)와 그 GameState가 생성됐는지부터 확인한다.
	ATopDownGameMode* GameMode = TW.World->GetAuthGameMode<ATopDownGameMode>();
	ATopDownGameState* GameState = TW.World->GetGameState<ATopDownGameState>();
	if (!TestNotNull(TEXT("기본 GameMode가 ATopDownGameMode 계열"), GameMode) || !TestNotNull(TEXT("GameState가 ATopDownGameState"), GameState))
	{
		return false;
	}

	APlayerController* PlayerController = TW.World->SpawnActor<APlayerController>();
	AActor* EnemyA = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(0, 0, TestZ));
	AActor* EnemyB = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(300, 0, TestZ));
	AActor* EnemyC = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(600, 0, TestZ));
	GameMode->RegisterEnemy(EnemyA);
	GameMode->RegisterEnemy(EnemyB);
	GameMode->RegisterEnemy(EnemyC);

	Damage(EnemyA, 999.f, PlayerController);
	TestEqual(TEXT("플레이어가 처치하면 처치 수 +1"), GameState->GetKillCount(), 1);

	Damage(EnemyB, 999.f, nullptr);
	TestEqual(TEXT("플레이어가 아닌 원인으로 죽으면 세지 않는다"), GameState->GetKillCount(), 1);

	GameState->SetGameOver();
	TestTrue(TEXT("게임 오버 상태"), GameState->IsGameOver());
	Damage(EnemyC, 999.f, PlayerController);
	TestEqual(TEXT("게임 오버 이후 처치는 세지 않는다"), GameState->GetKillCount(), 1);
	return true;
}

// ---------------------------------------------------------------------------------------------
// 입력 연결 검사. 행동 함수를 직접 부르는 위 테스트들은 "키 → 액션" 경로를 검사하지 않는다.
// 실제로 IMC 매핑을 deprecated 배열(Mappings)에 넣어서 런타임 매핑이 0개였던 문제를 놓친 적이 있다.
// UE 5.7부터 런타임은 DefaultKeyMappings.Mappings만 읽으므로, GetMappings()로 그 배열을 직접 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownInputMappingTest, "TopDown.Input.DefaultMappingContext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownInputMappingTest::RunTest(const FString& Parameters)
{
	const UInputMappingContext* IMC = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Default.IMC_Default"));
	if (!TestNotNull(TEXT("IMC_Default 로드"), IMC))
	{
		return false;
	}

	// 키 이름 → 기대하는 액션 이름
	const TMap<FName, FString> Expected = {
		{ EKeys::W.GetFName(), TEXT("IA_Move") },
		{ EKeys::A.GetFName(), TEXT("IA_Move") },
		{ EKeys::S.GetFName(), TEXT("IA_Move") },
		{ EKeys::D.GetFName(), TEXT("IA_Move") },
		{ EKeys::LeftMouseButton.GetFName(), TEXT("IA_MeleeAttack") },
		{ EKeys::RightMouseButton.GetFName(), TEXT("IA_Shotgun") },
		{ EKeys::LeftShift.GetFName(), TEXT("IA_Dash") },
		// 일시정지: ESC는 패키지 게임용, P는 PIE용 (PIE에서는 ESC가 플레이를 끝낸다)
		{ EKeys::Escape.GetFName(), TEXT("IA_Pause") },
		{ EKeys::P.GetFName(), TEXT("IA_Pause") },
		// 필살기
		{ EKeys::R.GetFName(), TEXT("IA_Ultimate") },
	};

	const TArray<FEnhancedActionKeyMapping>& Mappings = IMC->GetMappings();
	TestEqual(TEXT("런타임 매핑 개수"), Mappings.Num(), Expected.Num());

	for (const TPair<FName, FString>& Pair : Expected)
	{
		const FEnhancedActionKeyMapping* Found = Mappings.FindByPredicate(
			[&Pair](const FEnhancedActionKeyMapping& M) { return M.Key.GetFName() == Pair.Key; });
		if (TestNotNull(*FString::Printf(TEXT("%s 키 매핑 존재"), *Pair.Key.ToString()), Found))
		{
			TestEqual(*FString::Printf(TEXT("%s 키 → %s"), *Pair.Key.ToString(), *Pair.Value), GetNameSafe(Found->Action), Pair.Value);
		}
	}

	// IA_Move는 Axis2D여야 WASD 두 축이 합쳐진다
	if (const FEnhancedActionKeyMapping* Move = Mappings.FindByPredicate([](const FEnhancedActionKeyMapping& M) { return M.Key == EKeys::W; }))
	{
		TestTrue(TEXT("IA_Move는 Axis2D"), Move->Action && Move->Action->ValueType == EInputActionValueType::Axis2D);
	}

	// 일시정지 액션은 일시정지 중에도 동작해야 다시 눌러 풀 수 있다
	const FEnhancedActionKeyMapping* PauseMapping = Mappings.FindByPredicate([](const FEnhancedActionKeyMapping& M) { return M.Key == EKeys::P; });
	TestTrue(TEXT("IA_Pause는 일시정지 중에도 동작 (bTriggerWhenPaused)"), PauseMapping && PauseMapping->Action && PauseMapping->Action->bTriggerWhenPaused);

	// 컨트롤러 BP가 입력 에셋을 모두 참조하는지 (protected 프로퍼티라 리플렉션으로 읽는다)
	UClass* ControllerClass = StaticLoadClass(UObject::StaticClass(), nullptr, TEXT("/Game/Game/BP_TopDownPlayerController.BP_TopDownPlayerController_C"));
	if (TestNotNull(TEXT("컨트롤러 BP 로드"), ControllerClass))
	{
		const UObject* CDO = ControllerClass->GetDefaultObject();
		for (const TCHAR* PropName : { TEXT("DefaultMappingContext"), TEXT("MoveAction"), TEXT("MeleeAttackAction"), TEXT("ShotgunAction"), TEXT("DashAction"), TEXT("PauseAction"), TEXT("UltimateAction") })
		{
			const FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(ControllerClass, PropName);
			const UObject* Value = Prop ? Prop->GetObjectPropertyValue_InContainer(CDO) : nullptr;
			TestNotNull(*FString::Printf(TEXT("컨트롤러 BP의 %s 지정"), PropName), Value);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
