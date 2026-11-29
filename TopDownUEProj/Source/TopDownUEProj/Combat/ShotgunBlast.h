#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShotgunBlast.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * 산탄 부채꼴 폭발의 시각 효과. 판정은 AShotgunPellet이 하고, 이 액터는 보여 주기만 한다.
 *
 * - 충격파: 바닥과 평행한 평면 하나에 부채꼴 머티리얼(M_BlastSector)을 입혀, 꼭짓점에서 바깥으로 퍼지며 사라진다.
 *   부채꼴 모양은 머티리얼이 월드 좌표로 계산한다(Apex, Dir, Radius, CosHalf). 판정과 같은 숫자를 그대로 넘기므로
 *   보이는 범위와 맞는 범위가 정확히 같다.
 * - 파편: 작은 메시 여러 개를 부채꼴 안쪽으로 흩뿌린다(InstancedStaticMesh 하나, 드로우콜 1).
 *   Niagara 대신 이렇게 한 이유: MCP로 Niagara 에미터 그래프를 구성할 수 없고, 이 정도 개수면 C++로 움직이는 편이
 *   단순하며 자동화 테스트로 확인할 수 있다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AShotgunBlast : public AActor
{
	GENERATED_BODY()

public:
	AShotgunBlast();

	virtual void Tick(float DeltaSeconds) override;

	void Init(const FVector& Apex, const FVector& Direction, float Radius, float HalfAngleDeg);

	int32 GetSparkCount() const;
	float GetAge() const { return Age; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Wave;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Sparks;

	// 충격파가 끝까지 퍼지는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0.01", Units = "s"))
	float ExpandTime = 0.12f;

	// 전체 수명 (퍼진 뒤 사라지는 시간 포함)
	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0.02", Units = "s"))
	float Lifetime = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0"))
	int32 SparkCount = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Blast", meta = (ClampMin = "0"))
	float SparkScale = 0.08f;

private:
	struct FSpark
	{
		FVector Velocity;
		float Spin;
	};
	TArray<FSpark> SparkData;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WaveMaterial;

	FVector Origin = FVector::ZeroVector;
	float Age = 0.f;
};
