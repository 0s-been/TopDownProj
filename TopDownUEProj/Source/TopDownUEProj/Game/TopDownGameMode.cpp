#include "Game/TopDownGameMode.h"

#include "Combat/HealthComponent.h"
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
		// 적이 파괴되면 컴포넌트와 함께 델리게이트도 사라지므로 따로 해제할 필요가 없다.
		Health->OnDeath.AddUniqueDynamic(this, &ThisClass::HandleEnemyDeath);
	}
}

void ATopDownGameMode::HandlePlayerDeath(UHealthComponent* HealthComponent, AController* Killer)
{
	if (ATopDownGameState* State = GetTopDownGameState())
	{
		State->SetGameOver();
	}
}

void ATopDownGameMode::HandleEnemyDeath(UHealthComponent* HealthComponent, AController* Killer)
{
	// 플레이어가 죽인 경우만 처치로 센다
	if (Killer && Killer->IsPlayerController())
	{
		if (ATopDownGameState* State = GetTopDownGameState())
		{
			State->AddKill();
		}
	}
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
