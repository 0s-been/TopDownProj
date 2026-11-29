#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UltimateThrust.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * 필살기 찌르기의 시각 효과: 일직선 광선(진공참) + 광선을 감싸는 소닉붐 고리들.
 *
 * - 광선: 실린더 두 개(바깥 Beam, 안쪽 Core)를 찌르는 방향으로 길게 늘인다. BeamExtendTime 동안 앞으로 뻗어 나가고,
 *   그 뒤 굵기가 줄어들며 사라진다.
 * - 고리: 광선 축을 둘러싼 원 위에 작은 큐브들(InstancedStaticMesh 하나)을 놓는다. 고리 k는 시작점에서 멀수록 조금 늦게
 *   생기고(소닉붐이 앞으로 지나가는 느낌), 생긴 뒤 반지름이 커지며 큐브가 작아져 사라진다(압력파).
 * - 같은 클래스를 값만 바꿔 후속 풍압(굵은 고리, 광선 없음)에도 쓴다. 전부 무채색 머티리얼(BP에서 지정).
 * - 보여 주기만 한다. 판정은 UUltimateComponent가 한다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AUltimateThrust : public AActor
{
	GENERATED_BODY()

public:
	AUltimateThrust();

	virtual void Tick(float DeltaSeconds) override;

	void Init(const FVector& Start, const FVector& Direction, float Length);

	// 시간에 맞춰 모양을 갱신한다 (Tick이 부르고, 테스트에서도 부른다)
	void Advance(float DeltaSeconds);

	int32 GetRingCubeCount() const;
	float GetLength() const { return BeamLength; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Core;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Rings;

	// 광선 굵기(반지름 cm). 0이면 광선을 그리지 않는다(풍압용).
	UPROPERTY(EditDefaultsOnly, Category = "Thrust", meta = (ClampMin = "0", Units = "cm"))
	float BeamRadius = 34.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust", meta = (ClampMin = "0", Units = "cm"))
	float CoreRadius = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust", meta = (ClampMin = "0.01", Units = "s"))
	float BeamExtendTime = 0.07f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust", meta = (ClampMin = "0.05", Units = "s"))
	float Duration = 0.6f;

	// 고리: 개수, 첫 고리 거리, 고리 사이 간격, 고리 하나의 큐브 수
	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0"))
	int32 RingCount = 9;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0", Units = "cm"))
	float FirstRingDistance = 220.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "10", Units = "cm"))
	float RingSpacing = 380.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "3"))
	int32 CubesPerRing = 22;

	// 고리 반지름: 시작 → 끝, 큐브 크기, 고리 하나가 퍼지는 시간, 멀리 있는 고리가 늦게 생기는 간격
	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0", Units = "cm"))
	float RingStartRadius = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0", Units = "cm"))
	float RingEndRadius = 190.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "1", Units = "cm"))
	float RingCubeSize = 16.f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0.05", Units = "s"))
	float RingLife = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0", Units = "s"))
	float RingDelayStep = 0.025f;

	// 멀어질수록 고리가 커지는 비율 (마하 콘처럼 뒤로 갈수록 넓어지는 모양)
	UPROPERTY(EditDefaultsOnly, Category = "Thrust|Rings", meta = (ClampMin = "0"))
	float RingGrowthPerRing = 0.06f;

private:
	FVector StartLocation = FVector::ZeroVector;
	FVector Forward = FVector::ForwardVector;
	float BeamLength = 1000.f;
	float Age = 0.f;
};
