// UI 로직 자동화 테스트 (HP바 지연 감소, 데미지 숫자 팝과 합산·색, HUD ViewModel).
// 화면 배치는 PIE에서 Slate 위젯 트리로 확인하고, 여기서는 "값이 어떻게 바뀌는가"를 검증한다.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerCharacter.h"
#include "Enemy/EnemyBase.h"
#include "EngineUtils.h"
#include "Game/TopDownGameState.h"
#include "GameFramework/PlayerController.h"
#include "UI/DamageNumberActor.h"
#include "UI/DamageNumberWidget.h"
#include "UI/DelayedBar.h"
#include "UI/HUDViewModel.h"

#include "Tests/TopDownTestHelpers.h"

using namespace TopDownTests;

namespace TopDownUITests
{
	APlayerCharacter* SpawnPossessedPlayer(FScopedTestWorld& TW, const FVector& Location, APlayerController*& OutPC)
	{
		APlayerCharacter* Player = TW.Spawn<APlayerCharacter>(PlayerClassPath, Location);
		OutPC = TW.World->SpawnActor<APlayerController>();
		if (Player && OutPC)
		{
			OutPC->Possess(Player);
		}
		return Player;
	}

	TArray<ADamageNumberActor*> GetNumbers(UWorld* World)
	{
		TArray<ADamageNumberActor*> Result;
		for (TActorIterator<ADamageNumberActor> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				Result.Add(*It);
			}
		}
		return Result;
	}
}

using namespace TopDownUITests;

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownDelayedBarTest, "TopDown.UI.DelayedHealthBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownDelayedBarTest::RunTest(const FString& Parameters)
{
	FDelayedBar Bar; // 기본값: 머무는 시간 0.4초, 초당 1.5만큼 줄어듦
	Bar.Snap(1.f);

	Bar.SetTarget(0.6f, 0.0);
	TestEqual(TEXT("피해: 앞쪽 바는 즉시 줄어든다"), Bar.Front, 0.6f);
	TestEqual(TEXT("피해: 빨간 바는 그대로 남는다"), Bar.Delayed, 1.f);

	Bar.Tick(0.3, 0.1f);
	TestEqual(TEXT("머무는 시간(0.4초) 안에는 빨간 바가 줄지 않는다"), Bar.Delayed, 1.f);

	Bar.Tick(0.5, 0.1f);
	TestEqual(TEXT("머무는 시간이 지나면 빠르게 줄어든다 (0.1초에 0.15)"), Bar.Delayed, 0.85f, 0.001f);

	for (int32 i = 0; i < 20; ++i)
	{
		Bar.Tick(0.6 + i * 0.1, 0.1f);
	}
	TestEqual(TEXT("빨간 바는 앞쪽 바 아래로 내려가지 않는다"), Bar.Delayed, 0.6f);

	Bar.SetTarget(0.9f, 3.0);
	TestEqual(TEXT("회복: 앞쪽 바 즉시"), Bar.Front, 0.9f);
	TestEqual(TEXT("회복: 빨간 바 없이 함께 올라간다"), Bar.Delayed, 0.9f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownDamageNumberPopTest, "TopDown.UI.DamageNumberPop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownDamageNumberPopTest::RunTest(const FString& Parameters)
{
	using W = UDamageNumberWidget;
	TestEqual(TEXT("작게 시작한다"), W::ScaleAt(0.f), 0.5f);
	TestEqual(TEXT("짧은 시간에 크게 튀어나온다"), W::ScaleAt(W::PopUpTime), W::PopScale, 0.01f);
	TestEqual(TEXT("곧 원래 크기로 돌아온다"), W::ScaleAt(W::PopSettleTime), 1.f, 0.01f);
	TestEqual(TEXT("이후에는 원래 크기"), W::ScaleAt(0.5f), 1.f);

	float Peak = 0.f;
	for (float T = 0.f; T < W::Lifetime; T += 0.005f)
	{
		Peak = FMath::Max(Peak, W::ScaleAt(T));
	}
	TestEqual(TEXT("가장 클 때가 팝 크기"), Peak, W::PopScale, 0.02f);

	TestEqual(TEXT("처음에는 불투명"), W::OpacityAt(0.f), 1.f);
	TestEqual(TEXT("FadeStart까지 불투명"), W::OpacityAt(W::FadeStart), 1.f);
	TestEqual(TEXT("수명이 끝나면 투명"), W::OpacityAt(W::Lifetime), 0.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownDamageNumberSpawnTest, "TopDown.UI.DamageNumberColorAndMerge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownDamageNumberSpawnTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(500, 0, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("적"), Enemy))
	{
		return false;
	}

	// 플레이어가 적을 때림 → 노랑. 같은 순간 들어온 두 발(산탄)은 숫자 하나로 합친다.
	Damage(Enemy, 6.f, PC);
	Damage(Enemy, 6.f, PC);
	TArray<ADamageNumberActor*> Numbers = GetNumbers(TW.World);
	if (TestEqual(TEXT("같은 순간 두 번 맞으면 숫자는 하나"), Numbers.Num(), 1))
	{
		TestEqual(TEXT("숫자는 합산된다 (6 + 6)"), Numbers[0]->GetAmount(), 12.f);
		TestTrue(TEXT("적이 맞으면 노랑"), Numbers[0]->GetColor().Equals(FLinearColor(1.f, 0.85f, 0.1f), 0.01f));
	}

	// 합치는 시간이 지나면 새 숫자를 띄운다
	TW.Advance(0.2f);
	Damage(Enemy, 5.f, PC);
	TestEqual(TEXT("시간이 지나서 맞으면 새 숫자"), GetNumbers(TW.World).Num(), 2);

	// 플레이어가 맞음 → 빨강
	Damage(Player, 10.f);
	ADamageNumberActor* Red = nullptr;
	for (ADamageNumberActor* N : GetNumbers(TW.World))
	{
		if (N->GetColor().R > 0.9f && N->GetColor().G < 0.3f)
		{
			Red = N;
		}
	}
	if (TestNotNull(TEXT("플레이어가 맞으면 빨간 숫자"), Red))
	{
		TestEqual(TEXT("빨간 숫자의 값"), Red->GetAmount(), 10.f);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownHUDViewModelTest, "TopDown.UI.HUDViewModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownHUDViewModelTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}

	UHUDViewModel* VM = NewObject<UHUDViewModel>();
	int32 PercentNotifies = 0;
	VM->AddFieldValueChangedDelegate(UHUDViewModel::FFieldNotificationClassDescriptor::HealthPercent,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda([&PercentNotifies](UObject*, UE::FieldNotification::FFieldId) { ++PercentNotifies; }));

	// HP: 연결하면 현재 값, 피해를 입으면 갱신과 알림
	VM->BindPlayer(Player);
	TestEqual(TEXT("연결 직후 현재 HP"), VM->GetCurrentHealth(), 100.f);
	TestEqual(TEXT("연결 직후 비율"), VM->GetHealthPercent(), 1.f);
	const int32 NotifiesBefore = PercentNotifies;
	Damage(Player, 30.f);
	TestEqual(TEXT("피해 후 HP"), VM->GetCurrentHealth(), 70.f);
	TestEqual(TEXT("피해 후 비율"), VM->GetHealthPercent(), 0.7f, 0.001f);
	TestTrue(TEXT("비율이 바뀌면 View에 알림이 간다 (FieldNotify)"), PercentNotifies > NotifiesBefore);

	// 같은 플레이어로 다시 연결해도 중복 구독하지 않는다
	VM->BindPlayer(Player);
	const int32 NotifiesAfterRebind = PercentNotifies;
	TW.Advance(0.6f); // 무적 시간 지나기
	Damage(Player, 10.f);
	TestEqual(TEXT("중복 구독 없음 (알림 1번)"), PercentNotifies - NotifiesAfterRebind, 1);

	// 처치 수
	ATopDownGameState* GameState = TW.World->GetGameState<ATopDownGameState>();
	VM->BindGameState(GameState);
	GameState->AddKill();
	TestEqual(TEXT("처치 수 반영"), VM->GetKillCount(), 1);

	// 쿨타임
	VM->UpdateCooldowns(Player);
	TestEqual(TEXT("쓰기 전 대시 쿨타임 0"), VM->GetDashCooldownRemaining(), 0.f);
	// 샷건은 2연발: 한 발 쏜 뒤에는 연사 간격만 기다리고, 두 발을 다 써야 5초 재장전이 걸린다
	Player->FireShotgun();
	VM->UpdateCooldowns(Player);
	TestTrue(TEXT("한 발 쏜 뒤에는 연사 간격만 기다림"), VM->GetShotgunCooldownRemaining() <= Player->GetSkillCooldownDuration(EPlayerSkill::Shotgun) + 0.001f
		&& VM->GetShotgunCooldownRemaining() < 1.f);
	TW.Advance(0.42f);
	Player->FireShotgun();
	VM->UpdateCooldowns(Player);
	TestTrue(TEXT("두 발을 다 쓰면 재장전(5초)"), VM->GetShotgunCooldownRemaining() > 4.5f);

	Player->Dash();
	VM->UpdateCooldowns(Player);
	TestEqual(TEXT("대시 직후 남은 쿨타임 = 전체 쿨타임"), VM->GetDashCooldownRemaining(), Player->GetSkillCooldownDuration(EPlayerSkill::Dash), 0.001f);
	TestEqual(TEXT("대시 직후 비율 1"), VM->GetDashCooldownRatio(), 1.f, 0.001f);
	TestTrue(TEXT("산탄 쿨타임도 반영"), VM->GetShotgunCooldownRemaining() > 0.f);
	TW.Advance(1.0f);
	VM->UpdateCooldowns(Player);
	TestEqual(TEXT("쿨타임이 끝나면 0 (대시 0.6초)"), VM->GetDashCooldownRemaining(), 0.f);
	TestTrue(TEXT("산탄(5초)은 아직 쿨타임 중"), VM->GetShotgunCooldownRemaining() > 3.5f);
	TW.Advance(Player->GetSkillCooldownDuration(EPlayerSkill::Shotgun));
	VM->UpdateCooldowns(Player);
	TestEqual(TEXT("쿨타임이 끝나면 0 (산탄 5초)"), VM->GetShotgunCooldownRatio(), 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
