#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MortarShell.generated.h"

class AAreaIndicator;
class UDamageType;
class USoundBase;
class UStaticMeshComponent;

/**
 * 포격형 엘리트의 곡사 포탄. 정해진 시간 동안 포물선을 그리며 날아가 떨어진 자리에서 원형 폭발한다.
 *
 * - 물리 대신 시간으로 위치를 정한다(시작 → 목표 직선 + 높이 포물선). 비행 시간과 떨어질 자리가 정확히 정해져서
 *   바닥 예고(차오르는 원)를 비행 시간에 딱 맞출 수 있다. "보고 피하는" 공격이 되려면 이 일치가 중요하다.
 * - 날아가는 동안에는 아무것과도 부딪히지 않는다. 판정은 떨어지는 순간 한 번(원 안의 플레이어).
 * - 위치 갱신은 시간의 함수(UpdateFlight)라 Tick과 테스트가 같은 코드를 쓴다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AMortarShell : public AActor
{
	GENERATED_BODY()

public:
	AMortarShell();

	virtual void Tick(float DeltaSeconds) override;

	// 스폰 직후 호출. Target은 바닥 높이의 떨어질 자리.
	void Launch(const FVector& Start, const FVector& Target, float FlightTime, float Radius, float Damage,
		TSubclassOf<UDamageType> DamageType, TSubclassOf<AAreaIndicator> IndicatorClass);

	// 시간에 맞춰 위치를 옮기고, 다 날았으면 폭발한다
	void UpdateFlight();

	bool HasExploded() const { return bExploded; }
	FVector GetTarget() const { return TargetLocation; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 포물선 꼭대기 높이 (비행 거리에 비례: 거리 x 이 비율, 최소 300)
	UPROPERTY(EditDefaultsOnly, Category = "Mortar", meta = (ClampMin = "0"))
	float ArcHeightRatio = 0.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Mortar")
	FLinearColor TelegraphColor = FLinearColor(1.f, 0.25f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Mortar")
	FLinearColor ExplosionColor = FLinearColor(1.f, 0.6f, 0.15f);

	UPROPERTY(EditDefaultsOnly, Category = "Mortar")
	TObjectPtr<USoundBase> ExplodeSound;

private:
	void Explode();

	FVector StartLocation = FVector::ZeroVector;
	FVector TargetLocation = FVector::ZeroVector;
	double LaunchTime = 0.0;
	float Flight = 1.f;
	float BlastRadius = 200.f;
	float BlastDamage = 10.f;
	float ArcHeight = 300.f;
	TSubclassOf<UDamageType> BlastDamageType;
	TSubclassOf<AAreaIndicator> AreaIndicatorClass;
	bool bExploded = false;
};
