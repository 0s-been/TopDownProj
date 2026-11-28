#include "Game/TopDownGameState.h"

void ATopDownGameState::AddKill()
{
	// 게임 오버 이후의 처치는 점수에 넣지 않는다 (플레이어가 죽는 순간 동시에 죽은 적 등)
	if (bGameOver)
	{
		return;
	}

	++KillCount;
	OnKillCountChanged.Broadcast(KillCount);
}

void ATopDownGameState::SetGameOver()
{
	if (bGameOver)
	{
		return;
	}

	bGameOver = true;
	OnGameOver.Broadcast();
}
