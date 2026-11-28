// 회복 아이템과 드롭 규칙 자동화 테스트. 실행 방법은 Docs/TechnicalDesign.md "자동화 테스트" 절 참고.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerCharacter.h"
#include "Enemy/EnemyBase.h"
#include "EngineUtils.h"
#include "Game/TopDownGameMode.h"
#include "Game/TopDownGameState.h"
#include "GameFramework/PlayerController.h"
#include "Item/HealthPickup.h"
#include "UObject/UnrealType.h"

#include "Tests/TopDownTestHelpers.h"

using namespace TopDownTests;

namespace TopDownItemTests
{
	const TCHAR* PickupClassPath = TEXT("/Game/Item/BP_HealthPickup.BP_HealthPickup_C");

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

	int32 CountPickups(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AHealthPickup> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				++Count;
			}
		}
		return Count;
	}

	// 드롭 확률은 protected 설정값이라 테스트에서는 리플렉션으로 바꾼다.
	void SetDropChance(ATopDownGameMode* GameMode, float Chance)
	{
		if (FFloatProperty* Prop = FindFProperty<FFloatProperty>(GameMode->GetClass(), TEXT("PickupDropChance")))
		{
			Prop->SetPropertyValue_InContainer(GameMode, Chance);
		}
	}
}

using namespace TopDownItemTests;

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownHealthPickupTest, "TopDown.Item.HealthPickup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownHealthPickupTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(500, 0, TestZ));
	AHealthPickup* PickupA = TW.Spawn<AHealthPickup>(PickupClassPath, FVector(1000, 0, TestZ));
	AHealthPickup* PickupB = TW.Spawn<AHealthPickup>(PickupClassPath, FVector(1000, 300, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("적"), Enemy) || !TestNotNull(TEXT("아이템"), PickupA))
	{
		return false;
	}
	const float Heal = PickupA->GetHealAmount();
	TestEqual(TEXT("회복량 25"), Heal, 25.f);
	TestTrue(TEXT("일정 시간 뒤 사라지도록 수명이 설정된다"), PickupA->GetLifeSpan() > 0.f);

	// HP가 가득 차 있으면 먹지 않고 남는다
	TestFalse(TEXT("HP가 가득 차면 줍지 않는다"), PickupA->TryPickup(Player));
	TestFalse(TEXT("줍지 않은 아이템은 남는다"), PickupA->IsActorBeingDestroyed());

	// 적은 줍지 못한다 (적이 다쳐 있어도)
	Damage(Enemy, 10.f, PC);
	const float EnemyHealth = GetHealth(Enemy);
	TestFalse(TEXT("적은 줍지 못한다"), PickupA->TryPickup(Enemy));
	TestEqual(TEXT("적 HP 그대로"), GetHealth(Enemy), EnemyHealth);

	// 다친 플레이어는 회복하고, 아이템은 사라진다
	Damage(Player, 40.f);
	TestEqual(TEXT("플레이어 HP 60"), GetHealth(Player), 60.f);
	TestTrue(TEXT("다친 플레이어는 줍는다"), PickupA->TryPickup(Player));
	TestEqual(TEXT("25 회복 → 85"), GetHealth(Player), 85.f);
	TestTrue(TEXT("주운 아이템은 사라진다"), !IsValid(PickupA) || PickupA->IsActorBeingDestroyed());

	// 최대 HP를 넘지 않는다 (85 + 25 → 100)
	TestTrue(TEXT("두 번째 아이템도 줍는다"), PickupB->TryPickup(Player));
	TestEqual(TEXT("최대 HP(100)를 넘지 않는다"), GetHealth(Player), 100.f);

	// 사망한 플레이어는 줍지 않는다
	AHealthPickup* PickupC = TW.Spawn<AHealthPickup>(PickupClassPath, FVector(1000, -300, TestZ));
	TW.Advance(0.6f); // 무적 시간(0.5초) 지나기
	Damage(Player, 999.f);
	TestFalse(TEXT("사망한 플레이어는 줍지 않는다"), PickupC->TryPickup(Player));
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownPickupDropTest, "TopDown.Game.PickupDropOnKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownPickupDropTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	ATopDownGameMode* GameMode = TW.World->GetAuthGameMode<ATopDownGameMode>();
	APlayerController* PC = TW.World->SpawnActor<APlayerController>();
	if (!TestNotNull(TEXT("GameMode"), GameMode))
	{
		return false;
	}

	auto SpawnRegisteredEnemy = [&](const FVector& Location)
	{
		AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, Location);
		GameMode->RegisterEnemy(Enemy);
		return Enemy;
	};

	// 확률 100%: 플레이어가 처치하면 그 자리에 떨어진다
	SetDropChance(GameMode, 1.f);
	const FVector KillLocation(300, 200, TestZ);
	Damage(SpawnRegisteredEnemy(KillLocation), 999.f, PC);
	TestEqual(TEXT("확률 100%면 처치 시 아이템이 생긴다"), CountPickups(TW.World), 1);
	for (TActorIterator<AHealthPickup> It(TW.World); It; ++It)
	{
		TestTrue(TEXT("아이템은 적이 죽은 자리에 생긴다"), It->GetActorLocation().Equals(KillLocation, 1.f));
	}

	// 플레이어가 아닌 원인으로 죽으면 떨어지지 않는다 (처치 수와 같은 기준)
	Damage(SpawnRegisteredEnemy(FVector(600, 0, TestZ)), 999.f, nullptr);
	TestEqual(TEXT("플레이어 처치가 아니면 떨어지지 않는다"), CountPickups(TW.World), 1);

	// 확률 0%: 떨어지지 않는다
	SetDropChance(GameMode, 0.f);
	Damage(SpawnRegisteredEnemy(FVector(900, 0, TestZ)), 999.f, PC);
	TestEqual(TEXT("확률 0%면 떨어지지 않는다"), CountPickups(TW.World), 1);

	// 게임 오버 뒤에는 떨어지지 않는다
	SetDropChance(GameMode, 1.f);
	TW.World->GetGameState<ATopDownGameState>()->SetGameOver();
	Damage(SpawnRegisteredEnemy(FVector(1200, 0, TestZ)), 999.f, PC);
	TestEqual(TEXT("게임 오버 뒤에는 떨어지지 않는다"), CountPickups(TW.World), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
