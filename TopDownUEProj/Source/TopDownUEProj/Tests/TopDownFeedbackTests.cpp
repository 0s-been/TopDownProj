// 타격감(HitReaction), 이펙트, 사운드 연결 자동화 테스트.
// 소리와 화면 흔들림 자체는 테스트로 들을 수/볼 수 없으므로, "연출이 언제 몇 번 걸리는가"와 "에셋이 연결됐는가"를 검증한다.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/PlayerCharacter.h"
#include "Combat/HitReactionComponent.h"
#include "Character/TopDownCharacterBase.h"
#include "Combat/ShotgunBlast.h"
#include "Combat/ShotgunPellet.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Combat/TopDownDamageType.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyBase.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundWave.h"
#include "UObject/UnrealType.h"

#include "Tests/TopDownTestHelpers.h"

using namespace TopDownTests;

namespace TopDownFeedbackTests
{
	const TCHAR* DTMeleePath = TEXT("/Game/Combat/DT_Melee.DT_Melee_C");
	const TCHAR* DTEnemyMeleePath = TEXT("/Game/Combat/DT_EnemyMelee.DT_EnemyMelee_C");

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

	// DamageType BP 클래스로 맞힌다 (타격감 수치가 DamageType에 있으므로).
	void HitWith(AActor* Target, const TCHAR* DamageTypePath, float Amount, const FVector& Direction, AController* Instigator)
	{
		UClass* DT = StaticLoadClass(UDamageType::StaticClass(), nullptr, DamageTypePath);
		FHitResult Hit;
		UGameplayStatics::ApplyPointDamage(Target, Amount, Direction, Hit, Instigator, nullptr, DT);
	}

	// protected 에셋 참조를 리플렉션으로 읽는다.
	UObject* ReadObjectProperty(const UObject* Object, const TCHAR* Name)
	{
		const FObjectPropertyBase* Prop = Object ? FindFProperty<FObjectPropertyBase>(Object->GetClass(), Name) : nullptr;
		return Prop ? Prop->GetObjectPropertyValue_InContainer(Object) : nullptr;
	}
}

using namespace TopDownFeedbackTests;

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownHitReactionEnemyTest, "TopDown.Feedback.HitReactionEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownHitReactionEnemyTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, FVector(300, 0, TestZ));
	UHitReactionComponent* Reaction = Enemy ? Enemy->GetHitReaction() : nullptr;
	if (!TestNotNull(TEXT("적과 HitReaction"), Reaction))
	{
		return false;
	}
	const UTopDownDamageType* DT = GetDefault<UTopDownDamageType>(StaticLoadClass(UDamageType::StaticClass(), nullptr, DTMeleePath));

	HitWith(Enemy, DTMeleePath, 5.f, FVector(1, 0, 0), PC);
	TestEqual(TEXT("히트 플래시가 켜진다"), Reaction->GetFlashAlpha(), 1.f);
	TestEqual(TEXT("연출 1회"), Reaction->GetReactionCount(), 1);

	// 실제로 화면에 그려지는 메시 머티리얼에 HitFlash가 들어갔는지 (플래시가 안 보이던 버그의 확인 지점)
	{
		int32 FlashingMaterials = 0;
		TArray<UMeshComponent*> Meshes;
		Enemy->GetComponents<UMeshComponent>(Meshes);
		for (const UMeshComponent* Mesh : Meshes)
		{
			if (Mesh->IsA<UWidgetComponent>())
			{
				continue;
			}
			for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
			{
				const UMaterialInterface* Material = Mesh->GetMaterial(Index);
				float Value = 0.f;
				FHashedMaterialParameterInfo Info(TEXT("HitFlash"));
				const bool bHasParam = Material && Material->GetScalarParameterValue(Info, Value);
				AddInfo(FString::Printf(TEXT("%s[%d]: %s (부모 %s) HitFlash=%s %.2f"), *Mesh->GetName(), Index,
					*GetNameSafe(Material), Material ? *GetNameSafe(Material->GetMaterial()) : TEXT("-"), bHasParam ? TEXT("있음") : TEXT("없음"), Value));
				// MID는 부모 머티리얼에 없는 파라미터 값도 저장만 해 두므로, 값만 보면 통과처럼 보인다.
				// 실제로 화면에 반영되려면 베이스 머티리얼이 HitFlash를 쓰는 M_Character여야 한다.
				const bool bUsesCharacterMaterial = Material && Material->GetMaterial() && Material->GetMaterial()->GetName() == TEXT("M_Character");
				FlashingMaterials += (bHasParam && Value > 0.99f && bUsesCharacterMaterial) ? 1 : 0;
			}
		}
		TestTrue(TEXT("보이는 메시 머티리얼의 HitFlash가 1이 된다"), FlashingMaterials > 0);
	}
	TestTrue(TEXT("적은 경직된다"), Reaction->IsStaggered());
	const FVector Launch = Enemy->GetCharacterMovement()->PendingLaunchVelocity;
	AddInfo(FString::Printf(TEXT("넉백 속도: %s (DT_Melee %.0f)"), *Launch.ToCompactString(), DT->KnockbackStrength));
	TestEqual(TEXT("맞은 방향(+X)으로 DamageType 세기만큼 넉백"), static_cast<float>(Launch.X), DT->KnockbackStrength, 1.f);
	TestEqual(TEXT("넉백은 XY 평면만"), static_cast<float>(Launch.Z), 0.f, 0.01f);

	// 산탄처럼 같은 순간 여러 발: 데미지는 들어가지만 연출은 한 번
	const float HealthBefore = GetHealth(Enemy);
	HitWith(Enemy, DTMeleePath, 5.f, FVector(1, 0, 0), PC);
	HitWith(Enemy, DTMeleePath, 5.f, FVector(1, 0, 0), PC);
	TestEqual(TEXT("데미지는 발마다 들어간다"), GetHealth(Enemy), HealthBefore - 10.f);
	TestEqual(TEXT("연출은 묶여서 여전히 1회"), Reaction->GetReactionCount(), 1);

	// 경직은 DamageType의 시간만큼만
	TW.Advance(DT->StaggerDuration + 0.05f);
	TestFalse(TEXT("경직 시간이 지나면 풀린다"), Reaction->IsStaggered());

	// 시간이 지난 뒤의 피격은 새 연출
	HitWith(Enemy, DTMeleePath, 5.f, FVector(1, 0, 0), PC);
	TestEqual(TEXT("시간이 지난 피격은 새 연출"), Reaction->GetReactionCount(), 2);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownStaggerCancelsAttackTest, "TopDown.Feedback.StaggerCancelsEnemyAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownStaggerCancelsAttackTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	const FVector EnemyLocation(100, 0, TestZ);
	AEnemyBase* Enemy = TW.Spawn<AEnemyBase>(MeleeEnemyClassPath, EnemyLocation, (FVector(0, 0, TestZ) - EnemyLocation).Rotation());
	AEnemyAIController* AI = Enemy ? Cast<AEnemyAIController>(Enemy->GetController()) : nullptr;
	if (!TestNotNull(TEXT("AI"), AI))
	{
		return false;
	}

	AI->TickBehavior();
	TestTrue(TEXT("사거리 안: 공격 준비 시작"), Enemy->IsAttacking());

	// 준비 중에 플레이어가 먼저 때리면 경직 → 공격이 끊긴다
	HitWith(Enemy, DTMeleePath, 5.f, FVector(1, 0, 0), PC);
	TestEqual(TEXT("경직 중에는 대기 상태"), static_cast<int32>(AI->TickBehavior()), static_cast<int32>(EEnemyAIState::Idle));
	TestFalse(TEXT("준비 중이던 공격이 취소된다"), Enemy->IsAttacking());

	// 원래 판정 시각이 지나도 플레이어는 맞지 않는다
	TW.Advance(Enemy->GetEnemyData() ? 0.6f : 0.6f);
	AI->TickBehavior();
	TestEqual(TEXT("끊긴 공격으로는 피해가 없다"), GetHealth(Player), 100.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownPlayerNoStaggerTest, "TopDown.Feedback.PlayerHitNoStagger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownPlayerNoStaggerTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	UHitReactionComponent* Reaction = Player ? Player->GetHitReaction() : nullptr;
	if (!TestNotNull(TEXT("플레이어 HitReaction"), Reaction))
	{
		return false;
	}

	HitWith(Player, DTEnemyMeleePath, 10.f, FVector(-1, 0, 0), nullptr);
	TestEqual(TEXT("플레이어도 히트 플래시"), Reaction->GetFlashAlpha(), 1.f);
	TestFalse(TEXT("플레이어는 경직되지 않는다 (BP에서 끔)"), Reaction->IsStaggered());
	TestTrue(TEXT("맞아도 바로 행동할 수 있다"), Player->CanAct());
	TestTrue(TEXT("플레이어도 넉백은 받는다"), !Player->GetCharacterMovement()->PendingLaunchVelocity.IsNearlyZero());
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownPelletFlightTest, "TopDown.Feedback.ShotgunPelletFlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownPelletFlightTest::RunTest(const FString& Parameters)
{
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	if (!TestNotNull(TEXT("플레이어"), Player))
	{
		return false;
	}

	Player->FireShotgun();
	TArray<AShotgunPellet*> Pellets;
	for (TActorIterator<AShotgunPellet> It(TW.World); It; ++It)
	{
		Pellets.Add(*It);
	}
	if (!TestEqual(TEXT("7발이 투사체로 생긴다"), Pellets.Num(), 7))
	{
		return false;
	}
	const float Speed = Pellets[0]->GetSpeed();
	const float Range = 3000.f; // 예전 히트스캔 사거리(1000)의 3배
	const float FlightTime = Range / Speed;

	// 사거리 = 속도 × 수명
	for (const AShotgunPellet* Pellet : Pellets)
	{
		TestEqual(TEXT("수명이 사거리/속도로 정해진다"), Pellet->InitialLifeSpan, FlightTime, 0.001f);
	}

	// 탄은 부채꼴(40도)로 퍼지고, 각 탄은 날아가는 방향을 본다
	float MinYaw = 180.f, MaxYaw = -180.f;
	for (const AShotgunPellet* Pellet : Pellets)
	{
		const float VelocityYaw = Pellet->GetFlightVelocity().Rotation().Yaw;
		MinYaw = FMath::Min(MinYaw, VelocityYaw);
		MaxYaw = FMath::Max(MaxYaw, VelocityYaw);
		TestEqual(TEXT("탄이 진행 방향을 본다"), static_cast<float>(Pellet->GetActorRotation().Yaw), VelocityYaw, 0.5f);
		TestEqual(TEXT("속도 크기"), static_cast<float>(Pellet->GetFlightVelocity().Size()), Speed, 1.f);
	}
	TestEqual(TEXT("탄이 퍼지는 전체 각도 40도"), MaxYaw - MinYaw, 40.f, 0.5f);

	// 사거리의 절반을 날려도 아무것도 없으면 그대로 난다
	StepPellets(TW, FlightTime * 0.5f);
	float MaxDistance = 0.f;
	int32 Alive = 0;
	for (TActorIterator<AShotgunPellet> It(TW.World); It; ++It)
	{
		++Alive;
		MaxDistance = FMath::Max(MaxDistance, static_cast<float>(FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation())));
	}
	AddInfo(FString::Printf(TEXT("속도 %.0f, 수명 %.2f초, 절반 시간 뒤 최대 거리 %.0f"), Speed, FlightTime, MaxDistance));
	TestEqual(TEXT("사거리 절반에서는 모두 날고 있다"), Alive, 7);
	// 출발점이 캡슐 앞(34cm)이고, 스폰 직후 이동 컴포넌트가 한 프레임 움직이므로 그만큼 더한다.
	TestEqual(TEXT("사거리 절반쯤 날아갔다"), MaxDistance, 34.f + Range * 0.5f + Speed / 60.f, 60.f);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownPelletBlastTest, "TopDown.Feedback.ShotgunPelletBlast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownPelletBlastTest::RunTest(const FString& Parameters)
{
	// 부채꼴 판정 자체 (꼭짓점 원점, +X 방향, 반지름 350, 반각 30도)
	const FVector Apex = FVector::ZeroVector;
	const FVector Dir = FVector::ForwardVector;
	TestTrue(TEXT("정면 안쪽"), AShotgunPellet::IsInBlastSector(Apex, Dir, 350.f, 30.f, FVector(300, 0, 0), 0.f));
	TestTrue(TEXT("반각 안(25도)"), AShotgunPellet::IsInBlastSector(Apex, Dir, 350.f, 30.f, FVector(200, 0, 0).RotateAngleAxis(25.f, FVector::UpVector), 0.f));
	TestFalse(TEXT("반각 밖(40도)"), AShotgunPellet::IsInBlastSector(Apex, Dir, 350.f, 30.f, FVector(200, 0, 0).RotateAngleAxis(40.f, FVector::UpVector), 0.f));
	TestFalse(TEXT("반지름 밖"), AShotgunPellet::IsInBlastSector(Apex, Dir, 350.f, 30.f, FVector(400, 0, 0), 0.f));
	TestFalse(TEXT("뒤쪽(쏜 사람 쪽)"), AShotgunPellet::IsInBlastSector(Apex, Dir, 350.f, 30.f, FVector(-100, 0, 0), 0.f));
	TestTrue(TEXT("몸이 걸치면 맞는다"), AShotgunPellet::IsInBlastSector(Apex, Dir, 350.f, 30.f, FVector(380, 0, 0), 34.f));

	// 실제 발사: A(500)에 가운데 탄만 맞고, 바로 뒤 B(700)는 폭발에 맞고, 옆의 C(700, 300)는 범위 밖.
	// 다른 탄은 6.67도 간격이라 A까지(출발점 34에서 466cm) 옆으로 54cm → 맞는 폭(캡슐 34 + 탄 10 = 44)을 벗어난다.
	FScopedTestWorld TW;
	APlayerController* PC = nullptr;
	APlayerCharacter* Player = SpawnPossessedPlayer(TW, FVector(0, 0, TestZ), PC);
	AActor* A = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(500, 0, TestZ));
	AActor* B = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(700, 0, TestZ));
	AActor* C = TW.Spawn<ATopDownCharacterBase>(DummyClassPath, FVector(700, 300, TestZ));
	if (!TestNotNull(TEXT("플레이어"), Player) || !TestNotNull(TEXT("더미"), C))
	{
		return false;
	}

	Player->FireShotgun();
	const AShotgunPellet* PelletCDO = nullptr;
	for (TActorIterator<AShotgunPellet> It(TW.World); It; ++It)
	{
		PelletCDO = GetDefault<AShotgunPellet>(It->GetClass());
		break;
	}
	if (!TestNotNull(TEXT("탄 BP"), PelletCDO))
	{
		return false;
	}

	// 폭발 효과는 수명이 짧으므로 생긴 순간을 잡으려고 한 프레임씩 흘린다
	int32 BlastCount = 0;
	int32 Sparks = 0;
	for (int32 Step = 0; Step < 30 && BlastCount == 0; ++Step)
	{
		StepPellets(TW, 1.f / 60.f);
		for (TActorIterator<AShotgunBlast> It(TW.World); It; ++It)
		{
			++BlastCount;
			Sparks = It->GetSparkCount();
		}
	}
	StepPellets(TW, 0.3f);

	AddInfo(FString::Printf(TEXT("A %.0f, B %.0f, C %.0f (탄 12, 폭발 %.0f)"), GetHealth(A), GetHealth(B), GetHealth(C), PelletCDO->GetBlastDamage()));
	TestEqual(TEXT("A: 가운데 탄 한 발만 맞는다 (폭발은 직접 맞은 대상 제외)"), GetHealth(A), 88.f);
	TestEqual(TEXT("B: A 뒤에 있어 폭발에 맞는다"), GetHealth(B), 100.f - PelletCDO->GetBlastDamage());
	TestEqual(TEXT("C: 부채꼴 밖이라 맞지 않는다"), GetHealth(C), 100.f);
	TestEqual(TEXT("폭발 시각 효과가 한 번 생긴다"), BlastCount, 1);
	TestTrue(TEXT("파편이 있다"), Sparks > 0);
	return true;
}

// ---------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTopDownFeedbackAssetsTest, "TopDown.Feedback.AssetsWired",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTopDownFeedbackAssetsTest::RunTest(const FString& Parameters)
{
	struct FCheck { const TCHAR* ClassPath; const TCHAR* Property; };
	const FCheck Checks[] = {
		{ PlayerClassPath, TEXT("MeleeSound") }, { PlayerClassPath, TEXT("ShotgunSound") }, { PlayerClassPath, TEXT("DashSound") },
		{ PlayerClassPath, TEXT("PelletClass") }, { TEXT("/Game/Combat/BP_ShotgunPellet.BP_ShotgunPellet_C"), TEXT("BlastClass") }, { PlayerClassPath, TEXT("DamageNumberClass") },
		{ MeleeEnemyClassPath, TEXT("WindupSound") }, { MeleeEnemyClassPath, TEXT("AttackSound") }, { MeleeEnemyClassPath, TEXT("DeathSound") },
		{ RangedEnemyClassPath, TEXT("WindupSound") }, { RangedEnemyClassPath, TEXT("AttackSound") }, { RangedEnemyClassPath, TEXT("DeathSound") },
		{ TEXT("/Game/Game/BP_TopDownGameMode.BP_TopDownGameMode_C"), TEXT("BackgroundMusic") },
		{ TEXT("/Game/Game/BP_TopDownGameMode.BP_TopDownGameMode_C"), TEXT("HealthPickupClass") },
		{ TEXT("/Game/Item/BP_HealthPickup.BP_HealthPickup_C"), TEXT("PickupSound") },
		{ TEXT("/Game/Combat/DT_Melee.DT_Melee_C"), TEXT("CameraShakeClass") },
		{ TEXT("/Game/Combat/DT_Shotgun.DT_Shotgun_C"), TEXT("CameraShakeClass") },
		{ TEXT("/Game/Combat/DT_EnemyMelee.DT_EnemyMelee_C"), TEXT("CameraShakeClass") },
		{ TEXT("/Game/Combat/DT_EnemyProjectile.DT_EnemyProjectile_C"), TEXT("CameraShakeClass") },
		{ TEXT("/Game/UI/WBP_Pause.WBP_Pause_C"), TEXT("ClickSound") },
	};
	for (const FCheck& Check : Checks)
	{
		UClass* Class = StaticLoadClass(UObject::StaticClass(), nullptr, Check.ClassPath);
		const UObject* CDO = Class ? Class->GetDefaultObject() : nullptr;
		TestNotNull(*FString::Printf(TEXT("%s 의 %s"), Check.ClassPath, Check.Property), ReadObjectProperty(CDO, Check.Property));
	}

	// 피격음은 각 캐릭터의 HitReaction 컴포넌트에 있다
	for (const TCHAR* Path : { PlayerClassPath, MeleeEnemyClassPath, RangedEnemyClassPath })
	{
		UClass* Class = StaticLoadClass(UObject::StaticClass(), nullptr, Path);
		const AActor* CDO = Class ? Cast<AActor>(Class->GetDefaultObject()) : nullptr;
		const UHitReactionComponent* Reaction = CDO ? CDO->FindComponentByClass<UHitReactionComponent>() : nullptr;
		TestNotNull(*FString::Printf(TEXT("%s 피격음"), Path), ReadObjectProperty(Reaction, TEXT("HitSound")));
	}

	const USoundWave* Music = LoadObject<USoundWave>(nullptr, TEXT("/Game/Audio/SW_BGM_Loop.SW_BGM_Loop"));
	TestTrue(TEXT("BGM은 반복 재생"), Music && Music->bLooping);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
