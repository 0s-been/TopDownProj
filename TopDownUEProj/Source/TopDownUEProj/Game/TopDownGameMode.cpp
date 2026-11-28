#include "Game/TopDownGameMode.h"

#include "TopDownUEProj.h"
#include "Combat/HealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Enemy/EnemyBase.h"
#include "Item/HealthPickup.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Game/TopDownGameState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

ATopDownGameMode::ATopDownGameMode()
{
	GameStateClass = ATopDownGameState::StaticClass();
	// DefaultPawnClass와 PlayerControllerClass는 2단계에서 플레이어 클래스를 만든 뒤 BP_TopDownGameMode에서 지정한다.
}

void ATopDownGameMode::SetPlayerDefaults(APawn* PlayerPawn)
{
	Super::SetPlayerDefaults(PlayerPawn);

	if (!PlayerPawn)
	{
		return;
	}

	// ATopDownCharacterBase로 캐스팅하지 않고 컴포넌트로 찾는다. 컴포넌트만 있으면 어떤 폰이든 동작한다.
	if (UHealthComponent* Health = PlayerPawn->FindComponentByClass<UHealthComponent>())
	{
		Health->OnDeath.AddUniqueDynamic(this, &ThisClass::HandlePlayerDeath);
	}
}

void ATopDownGameMode::RegisterEnemy(AActor* Enemy)
{
	if (!Enemy)
	{
		return;
	}

	if (UHealthComponent* Health = Enemy->FindComponentByClass<UHealthComponent>())
	{
		// 이미 등록된 적이면 다시 세지 않는다.
		if (Health->OnDeath.IsAlreadyBound(this, &ThisClass::HandleEnemyDeath))
		{
			return;
		}
		// 적이 파괴되면 컴포넌트와 함께 델리게이트도 사라지므로 따로 해제할 필요가 없다.
		Health->OnDeath.AddDynamic(this, &ThisClass::HandleEnemyDeath);
		if (!Health->IsDead())
		{
			++AliveEnemyCount;
		}
	}
}

void ATopDownGameMode::StartPlay()
{
	Super::StartPlay();

	if (bAutoSpawnEnemies && EnemySpawnTable.Num() > 0)
	{
		GetWorldTimerManager().SetTimer(SpawnTimer, this, &ThisClass::HandleSpawnTimer, SpawnInterval, true, FirstSpawnDelay);
		UE_LOG(LogTopDown, Log, TEXT("적 스폰 시작: %.1f초 뒤부터 %.1f초 간격, 최대 %d마리, 테이블 %d종"),
			FirstSpawnDelay, SpawnInterval, MaxAliveEnemies, EnemySpawnTable.Num());
	}
	else
	{
		UE_LOG(LogTopDown, Log, TEXT("적 자동 스폰 꺼짐 (bAutoSpawnEnemies=%d, 테이블 %d종)"), bAutoSpawnEnemies, EnemySpawnTable.Num());
	}
}

void ATopDownGameMode::HandleSpawnTimer()
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn)
	{
		UE_LOG(LogTopDown, Verbose, TEXT("스폰 건너뜀: 플레이어 폰 없음"));
		return;
	}
	TrySpawnEnemyAround(PlayerPawn->GetActorLocation());
}

AEnemyBase* ATopDownGameMode::TrySpawnEnemyAround(const FVector& Center)
{
	const ATopDownGameState* State = GetTopDownGameState();
	if ((State && State->IsGameOver()) || AliveEnemyCount >= MaxAliveEnemies)
	{
		UE_LOG(LogTopDown, Verbose, TEXT("스폰 건너뜀: 게임 오버=%d, 살아 있는 적 %d/%d"),
			State && State->IsGameOver(), AliveEnemyCount, MaxAliveEnemies);
		return nullptr;
	}

	const TSubclassOf<AEnemyBase> EnemyClass = PickEnemyClass();
	if (!EnemyClass)
	{
		UE_LOG(LogTopDown, Warning, TEXT("스폰 실패: 스폰 테이블에 유효한 적 클래스가 없음"));
		return nullptr;
	}

	UWorld* World = GetWorld();
	// 캡슐 절반 높이만큼 바닥 위에 세운다. CDO에서 읽으므로 스폰 전에 알 수 있다.
	const float HalfHeight = EnemyClass->GetDefaultObject<AEnemyBase>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// 바닥이 있고 다른 것과 겹치지 않는 자리를 몇 번 찾아본다. 매번 실패하면 이번 스폰은 건너뛴다.
	constexpr int32 MaxAttempts = 8;
	for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Radius = FMath::FRandRange(SpawnRadiusMin, FMath::Max(SpawnRadiusMin, SpawnRadiusMax));
		const FVector Candidate = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;

		// 바닥은 WorldStatic과 WorldDynamic 둘 다 본다. 엔진 맵 템플릿의 바닥처럼 Movable(BlockAllDynamic)이면
		// 오브젝트 타입이 WorldDynamic이라 WorldStatic만 보면 못 찾는다. (L_Arena에서 실제로 겪은 문제)
		// Pawn은 넣지 않는다. 다른 적의 머리 위에 스폰되면 안 되기 때문이다.
		FCollisionObjectQueryParams GroundTypes;
		GroundTypes.AddObjectTypesToQuery(ECC_WorldStatic);
		GroundTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
		FHitResult Ground;
		const bool bHasGround = World->LineTraceSingleByObjectType(Ground,
			Candidate + FVector(0.f, 0.f, 500.f), Candidate - FVector(0.f, 0.f, 2000.f), GroundTypes);
		if (!bHasGround)
		{
			UE_LOG(LogTopDown, Verbose, TEXT("스폰 후보 %d: 바닥 없음 %s"), Attempt, *Candidate.ToCompactString());
			continue;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		const FVector SpawnLocation = Ground.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 2.f);
		// 처음부터 플레이어 쪽을 보게 한다.
		const FRotator SpawnRotation = (Center - SpawnLocation).GetSafeNormal2D().Rotation();

		if (AEnemyBase* Enemy = World->SpawnActor<AEnemyBase>(EnemyClass, SpawnLocation, SpawnRotation, Params))
		{
			RegisterEnemy(Enemy);
			UE_LOG(LogTopDown, Log, TEXT("적 스폰: %s at %s (바닥: %s), 살아 있는 적 %d"),
				*Enemy->GetName(), *SpawnLocation.ToCompactString(), *GetNameSafe(Ground.GetActor()), AliveEnemyCount);
			return Enemy;
		}
		UE_LOG(LogTopDown, Verbose, TEXT("스폰 후보 %d: 겹쳐서 스폰 실패 %s"), Attempt, *SpawnLocation.ToCompactString());
	}
	UE_LOG(LogTopDown, Log, TEXT("스폰 실패: %d번 시도 모두 자리를 찾지 못함 (중심 %s)"), MaxAttempts, *Center.ToCompactString());
	return nullptr;
}

TSubclassOf<AEnemyBase> ATopDownGameMode::PickEnemyClass() const
{
	float TotalWeight = 0.f;
	for (const FEnemySpawnEntry& Entry : EnemySpawnTable)
	{
		if (Entry.EnemyClass && Entry.Weight > 0.f)
		{
			TotalWeight += Entry.Weight;
		}
	}
	if (TotalWeight <= 0.f)
	{
		return nullptr;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	for (const FEnemySpawnEntry& Entry : EnemySpawnTable)
	{
		if (!Entry.EnemyClass || Entry.Weight <= 0.f)
		{
			continue;
		}
		Roll -= Entry.Weight;
		if (Roll <= 0.f)
		{
			return Entry.EnemyClass;
		}
	}
	return EnemySpawnTable.Last().EnemyClass;
}

void ATopDownGameMode::HandlePlayerDeath(UHealthComponent* HealthComponent, AController* Killer)
{
	if (ATopDownGameState* State = GetTopDownGameState())
	{
		State->SetGameOver();
	}
	// 게임 오버 뒤에는 새 적을 내지 않는다.
	GetWorldTimerManager().ClearTimer(SpawnTimer);
}

void ATopDownGameMode::HandleEnemyDeath(UHealthComponent* HealthComponent, AController* Killer)
{
	AliveEnemyCount = FMath::Max(0, AliveEnemyCount - 1);

	// 플레이어가 죽인 경우만 처치로 센다
	if (!Killer || !Killer->IsPlayerController())
	{
		return;
	}

	ATopDownGameState* State = GetTopDownGameState();
	if (State)
	{
		State->AddKill();
	}

	// 처치 보상: 확률로 회복 아이템을 떨어뜨린다. 게임 오버 뒤에는 떨어뜨리지 않는다.
	const AActor* DeadEnemy = HealthComponent ? HealthComponent->GetOwner() : nullptr;
	const bool bGameOver = State && State->IsGameOver();
	if (DeadEnemy && !bGameOver && PickupDropChance > 0.f && FMath::FRand() < PickupDropChance)
	{
		SpawnHealthPickupAt(DeadEnemy->GetActorLocation());
	}
}

AHealthPickup* ATopDownGameMode::SpawnHealthPickupAt(const FVector& Location)
{
	if (!HealthPickupClass)
	{
		UE_LOG(LogTopDown, Warning, TEXT("회복 아이템 클래스가 지정되지 않았습니다 (BP_TopDownGameMode의 HealthPickupClass)."));
		return nullptr;
	}

	FActorSpawnParameters Params;
	// 적이 죽은 자리라 다른 적과 겹칠 수 있다. 트리거뿐이라 겹쳐도 문제없으므로 항상 생성한다.
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHealthPickup* Pickup = GetWorld()->SpawnActor<AHealthPickup>(HealthPickupClass, Location, FRotator::ZeroRotator, Params);
	UE_LOG(LogTopDown, Log, TEXT("회복 아이템 드롭: %s at %s"), *GetNameSafe(Pickup), *Location.ToCompactString());
	return Pickup;
}

void ATopDownGameMode::RestartGame()
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, /*bRemovePrefixString=*/ true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

ATopDownGameState* ATopDownGameMode::GetTopDownGameState() const
{
	return GetGameState<ATopDownGameState>();
}
