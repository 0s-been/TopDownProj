#pragma once

#include "CoreMinimal.h"

/**
 * HP바 지연 감소 계산. 위젯(HUD, 머리 위 HP바)이 공통으로 쓴다.
 *
 * - 앞쪽 바(Front)는 실제 HP 비율을 즉시 따라간다.
 * - 뒤쪽 빨간 바(Delayed)는 피해를 입으면 이전 값에 잠시(HoldTime) 머물다가 빠르게(DrainSpeed) 따라 내려간다.
 *   그래서 깎인 구간이 먼저 빨갛게 보인다.
 * - 회복할 때는 빨간 바 없이 둘 다 바로 올라간다.
 *
 * 화면 연출이므로 ViewModel이 아니라 View 쪽에서 계산한다 (ViewModel은 목표 비율만 가진다).
 * UObject가 아닌 순수 구조체라서 자동화 테스트로 바로 검증할 수 있다.
 */
struct FDelayedBar
{
	float Front = 1.f;
	float Delayed = 1.f;

	// 피해 후 빨간 바가 머무는 시간(초)
	float HoldTime = 0.4f;
	// 빨간 바가 줄어드는 속도 (초당 비율, 1 = 1초에 전체 바)
	float DrainSpeed = 1.5f;

	// 목표 비율이 바뀌었을 때 호출한다.
	void SetTarget(float NewRatio, double Now)
	{
		NewRatio = FMath::Clamp(NewRatio, 0.f, 1.f);
		if (NewRatio < Front)
		{
			// 피해: 앞쪽은 즉시, 빨간 바는 잠시 그대로
			HoldUntil = Now + HoldTime;
		}
		else
		{
			// 회복: 둘 다 즉시
			Delayed = NewRatio;
		}
		Front = NewRatio;
		Delayed = FMath::Max(Delayed, Front);
	}

	// 매 프레임 호출한다.
	void Tick(double Now, float DeltaSeconds)
	{
		if (Delayed > Front && Now >= HoldUntil)
		{
			Delayed = FMath::Max(Front, Delayed - DrainSpeed * DeltaSeconds);
		}
	}

	// 처음 표시할 때처럼 연출 없이 바로 맞춘다.
	void Snap(float Ratio)
	{
		Front = Delayed = FMath::Clamp(Ratio, 0.f, 1.f);
		HoldUntil = 0.0;
	}

private:
	double HoldUntil = 0.0;
};
