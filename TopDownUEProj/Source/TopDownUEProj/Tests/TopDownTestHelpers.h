// 자동화 테스트 공용 도우미. 테스트 .cpp 파일에서만 include한다.
#pragma once

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/HealthComponent.h"
#include "Combat/ShotgunPellet.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"

namespace TopDownTests
{
	// 테스트에 쓰는 BP 클래스. 수치(무적 시간, 데미지 타입, EnemyData)가 BP에 있으므로 C++ 클래스 대신 BP를 스폰한다.
	inline const TCHAR* PlayerClassPath = TEXT("/Game/Character/BP_PlayerCharacter.BP_PlayerCharacter_C");
	inline const TCHAR* DummyClassPath = TEXT("/Game/Dev/BP_TestDummy.BP_TestDummy_C");
	inline const TCHAR* MeleeEnemyClassPath = TEXT("/Game/Enemy/BP_EnemyMelee.BP_EnemyMelee_C");
	inline const TCHAR* RangedEnemyClassPath = TEXT("/Game/Enemy/BP_EnemyRanged.BP_EnemyRanged_C");

	// 캐릭터가 공중에 떠 있어도 판정에는 영향이 없다. 바닥 없이 같은 높이에 배치한다.
	inline constexpr float TestZ = 200.f;

	/**
	 * 테스트 하나 동안만 존재하는 게임 월드. 소멸할 때 월드를 정리한다.
	 *
	 * GameMode가 반드시 있어야 한다. 이유는 두 가지다.
	 * 1) APawn::ShouldTakeDamage는 월드에 Authority GameMode가 없으면 모든 데미지를 거부한다.
	 * 2) 액터의 BeginPlay는 GameMode::StartPlay → WorldSettings::NotifyBeginPlay 경로로 시작된다.
	 * 그래서 GameInstance를 만들고 SetGameMode로 프로젝트 기본 GameMode(BP_TopDownGameMode)를 생성한다.
	 * 실제 게임이 맵을 열 때와 같은 순서다.
	 */
	struct FScopedTestWorld
	{
		UWorld* World = nullptr;
		TStrongObjectPtr<UGameInstance> GameInstance;

		FScopedTestWorld()
		{
			GameInstance.Reset(NewObject<UGameInstance>(GEngine));
			GameInstance->InitializeStandalone();
			World = GameInstance->GetWorld();

			const FURL URL;
			World->SetGameMode(URL);
			World->InitializeActorsForPlay(URL);
			World->BeginPlay();
		}

		~FScopedTestWorld()
		{
			GameInstance->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		template <typename T>
		T* Spawn(const TCHAR* ClassPath, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator)
		{
			UClass* Class = StaticLoadClass(T::StaticClass(), nullptr, ClassPath);
			if (!Class)
			{
				return nullptr;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<T>(Class, Location, Rotation, Params);
		}

		// 월드 시간을 흘린다. 쿨다운, 무적 시간, 대시처럼 시간이 필요한 동작을 확인할 때 쓴다.
		void Advance(float Seconds, float Step = 1.f / 60.f)
		{
			for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += Step)
			{
				World->Tick(LEVELTICK_All, Step);
			}
		}
	};

	/**
	 * 산탄 투사체를 직접 움직인다. 이 테스트 월드에서는 이동 컴포넌트(CharacterMovement, ProjectileMovement)가
	 * 첫 프레임 뒤로 Tick하지 않는다(PIE에서는 정상). 그래서 탄을 비행 속도대로 스윕 이동시켜
	 * 실제와 같은 겹침(Overlap) 이벤트로 판정이 일어나게 한다.
	 */
	inline void StepPellets(FScopedTestWorld& TW, float Seconds, float Step = 1.f / 60.f)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += Step)
		{
			TArray<AShotgunPellet*> Pellets;
			for (TActorIterator<AShotgunPellet> It(TW.World); It; ++It)
			{
				Pellets.Add(*It);
			}
			for (AShotgunPellet* Pellet : Pellets)
			{
				if (IsValid(Pellet))
				{
					Pellet->AddActorWorldOffset(Pellet->GetFlightVelocity() * Step, true);
				}
			}
			TW.World->Tick(LEVELTICK_All, Step);
		}
	}

	inline float GetHealth(const AActor* Actor)
	{
		const UHealthComponent* Health = Actor ? Actor->FindComponentByClass<UHealthComponent>() : nullptr;
		return Health ? Health->GetHealth() : -1.f;
	}

	inline void Damage(AActor* Target, float Amount, AController* Instigator = nullptr)
	{
		FHitResult Hit;
		UGameplayStatics::ApplyPointDamage(Target, Amount, FVector::ForwardVector, Hit, Instigator, nullptr, UDamageType::StaticClass());
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
