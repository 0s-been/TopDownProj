#include "Game/TopDownGameMode.h"

#include "TopDownUEProj.h"
#include "Character/PlayerCharacter.h"
#include "Character/UltimateComponent.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeshBurst.h"
#include "Enemy/EnemyData.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Enemy/EnemyBase.h"
#include "Item/HealthPickup.h"
#include "Item/PickupBase.h"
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
			++AliveByClass.FindOrAdd(Enemy->GetClass());
		}
	}
}

void ATopDownGameMode::StartPlay()
{
	Super::StartPlay();

	if (BackgroundMusic)
	{
		// 2D(위치 없음) 재생. 레벨을 다시 열면(재시작) 새로 시작한다.
		MusicComponent = UGameplayStatics::SpawnSound2D(this, BackgroundMusic, MusicVolume, 1.f, 0.f, nullptr, false, false);
	}

	// 종류별 스폰 쿨다운은 게임 시작부터 센다. 엘리트는 시작 직후가 아니라 쿨다운이 지나야 처음 나온다.
	SetSpawnTable(EnemySpawnTable);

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

	const int32 EntryIndex = PickSpawnEntry();
	if (EntryIndex == INDEX_NONE)
	{
		UE_LOG(LogTopDown, Verbose, TEXT("스폰 건너뜀: 지금 낼 수 있는 적 종류가 없음 (쿨다운 또는 종류별 최대 수)"));
		return nullptr;
	}
	const FEnemySpawnEntry& Entry = EnemySpawnTable[EntryIndex];

	// 무리: 첫 마리를 원형 띠에 내고, 나머지는 그 둘레(반지름 250 안)에 붙여서 낸다.
	// 전체 최대 수와 종류별 최대 수를 넘지 않는 만큼만 낸다.
	int32 Count = FMath::Min(Entry.GroupSize, MaxAliveEnemies - AliveEnemyCount);
	if (Entry.MaxAlive > 0)
	{
		Count = FMath::Min(Count, Entry.MaxAlive - GetAliveCountOf(Entry.EnemyClass));
	}

	AEnemyBase* First = SpawnOneAround(Entry.EnemyClass, Center, SpawnRadiusMin, SpawnRadiusMax);
	if (!First)
	{
		return nullptr;
	}
	for (int32 i = 1; i < Count; ++i)
	{
		SpawnOneAround(Entry.EnemyClass, First->GetActorLocation(), 120.f, 250.f);
	}

	if (Entry.SpawnCooldown > 0.f)
	{
		NextSpawnTimeByClass.Add(Entry.EnemyClass.Get(), GetWorld()->GetTimeSeconds() + Entry.SpawnCooldown);
	}
	return First;
}

AEnemyBase* ATopDownGameMode::SpawnOneAround(TSubclassOf<AEnemyBase> EnemyClass, const FVector& Center, float RadiusMin, float RadiusMax)
{
	UWorld* World = GetWorld();
	// 캡슐 절반 높이만큼 바닥 위에 세운다. CDO에서 읽으므로 스폰 전에 알 수 있다.
	const float HalfHeight = EnemyClass->GetDefaultObject<AEnemyBase>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// 바닥이 있고 다른 것과 겹치지 않는 자리를 몇 번 찾아본다. 매번 실패하면 이번 스폰은 건너뛴다.
	constexpr int32 MaxAttempts = 8;
	for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Radius = FMath::FRandRange(RadiusMin, FMath::Max(RadiusMin, RadiusMax));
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

int32 ATopDownGameMode::GetAliveCountOf(UClass* EnemyClass) const
{
	const int32* Count = AliveByClass.Find(EnemyClass);
	return Count ? *Count : 0;
}

int32 ATopDownGameMode::PickSpawnEntry() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	auto IsAvailable = [&](const FEnemySpawnEntry& Entry)
	{
		if (!Entry.EnemyClass || Entry.Weight <= 0.f)
		{
			return false;
		}
		if (const double* Next = NextSpawnTimeByClass.Find(Entry.EnemyClass.Get()); Next && Now < *Next)
		{
			return false;
		}
		return Entry.MaxAlive <= 0 || GetAliveCountOf(Entry.EnemyClass) < Entry.MaxAlive;
	};

	float TotalWeight = 0.f;
	for (const FEnemySpawnEntry& Entry : EnemySpawnTable)
	{
		TotalWeight += IsAvailable(Entry) ? Entry.Weight : 0.f;
	}
	if (TotalWeight <= 0.f)
	{
		return INDEX_NONE;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	int32 LastAvailable = INDEX_NONE;
	for (int32 i = 0; i < EnemySpawnTable.Num(); ++i)
	{
		if (!IsAvailable(EnemySpawnTable[i]))
		{
			continue;
		}
		LastAvailable = i;
		Roll -= EnemySpawnTable[i].Weight;
		if (Roll <= 0.f)
		{
			return i;
		}
	}
	return LastAvailable;
}

void ATopDownGameMode::SetSpawnTable(const TArray<FEnemySpawnEntry>& Table)
{
	EnemySpawnTable = Table;
	NextSpawnTimeByClass.Reset();
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FEnemySpawnEntry& Entry : EnemySpawnTable)
	{
		if (Entry.EnemyClass && Entry.SpawnCooldown > 0.f)
		{
			NextSpawnTimeByClass.Add(Entry.EnemyClass.Get(), Now + Entry.SpawnCooldown);
		}
	}
}
void ATopDownGameMode::HandlePlayerDeath(UHealthComponent* HealthComponent, AController* Killer)
{
	if (ATopDownGameState* State = GetTopDownGameState())
	{
		State->SetGameOver();
	}
	// 게임 오버 뒤에는 새 적을 내지 않는다.
	GetWorldTimerManager().ClearTimer(SpawnTimer);

	// BGM을 서서히 줄여 "끝났다"는 느낌을 준다.
	if (MusicComponent)
	{
		MusicComponent->FadeOut(1.5f, 0.f);
	}
}

void ATopDownGameMode::HandleEnemyDeath(UHealthComponent* HealthComponent, AController* Killer)
{
	AliveEnemyCount = FMath::Max(0, AliveEnemyCount - 1);
	if (AActor* DeadActor = HealthComponent ? HealthComponent->GetOwner() : nullptr)
	{
		if (int32* Count = AliveByClass.Find(DeadActor->GetClass()))
		{
			*Count = FMath::Max(0, *Count - 1);
		}
		// 누가 죽였든 사망 연출은 낸다
		SpawnDeathPop(DeadActor);
	}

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

	// 필살기 게이지: 처치한 적의 점수만큼 (엘리트는 크게)
	if (APlayerCharacter* Player = Cast<APlayerCharacter>(Killer->GetPawn()))
	{
		const AEnemyBase* Enemy = Cast<AEnemyBase>(DeadEnemy);
		const UEnemyData* Data = Enemy ? Enemy->GetEnemyData() : nullptr;
		if (UUltimateComponent* Ultimate = Player->GetUltimate())
		{
			Ultimate->AddCharge(Data ? Data->UltimateCharge : 1.f);
		}
	}
	const bool bGameOver = State && State->IsGameOver();
	if (DeadEnemy && !bGameOver && PickupDropChance > 0.f && FMath::FRand() < PickupDropChance)
	{
		SpawnHealthPickupAt(DeadEnemy->GetActorLocation());
	}
	else if (DeadEnemy && !bGameOver && AmmoDropChance > 0.f && FMath::FRand() < AmmoDropChance)
	{
		// 탄약: 샷건을 더 자주 쓰게 만드는 보상. 회복과 겹치지 않게 둘 중 하나만 떨어진다.
		// 탄약이 떨어질 때 그중 BurningAmmoChance로 불타는 탄약이 대신 떨어진다.
		SpawnAmmoPickupAt(DeadEnemy->GetActorLocation(), BurningAmmoChance > 0.f && FMath::FRand() < BurningAmmoChance);
	}
}

AMeshBurst* ATopDownGameMode::SpawnDeathPop(AActor* DeadActor)
{
	const AEnemyBase* Enemy = Cast<AEnemyBase>(DeadActor);
	const UEnemyData* Data = Enemy ? Enemy->GetEnemyData() : nullptr;
	if (!DeathPopClass || !Data)
	{
		return nullptr;
	}
	// 몸 가운데에서 위쪽으로 넓게 터진다. 몸은 바로 숨겨서 "몸이 조각으로 터졌다"처럼 보이게 한다.
	AMeshBurst* Pop = AMeshBurst::SpawnBurst(GetWorld(), DeathPopClass, DeadActor->GetActorLocation(), FVector::UpVector,
		Data->DeathPopScale, &Data->DeathColor);
	DeadActor->SetActorHiddenInGame(true);
	return Pop;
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

APickupBase* ATopDownGameMode::SpawnAmmoPickupAt(const FVector& Location, bool bBurning)
{
	const TSubclassOf<APickupBase> Class = (bBurning && BurningAmmoPickupClass) ? BurningAmmoPickupClass : AmmoPickupClass;
	if (!Class)
	{
		UE_LOG(LogTopDown, Warning, TEXT("탄약 아이템 클래스가 지정되지 않았습니다 (BP_TopDownGameMode의 AmmoPickupClass)."));
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APickupBase* Pickup = GetWorld()->SpawnActor<APickupBase>(Class, Location, FRotator::ZeroRotator, Params);
	UE_LOG(LogTopDown, Log, TEXT("탄약 아이템 드롭: %s at %s"), *GetNameSafe(Pickup), *Location.ToCompactString());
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
