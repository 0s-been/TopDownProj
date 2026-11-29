#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GroundScar.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * 바닥이 크게 파인 듯한 잔상 (필살기 여파). 메시를 바꾸지 않고 바닥 위 평면 하나에 픽셀 그림으로 착시만 준다.
 *
 * - M_GroundScar: 월드 좌표를 바닥과 같은 12cm 칸으로 끊어서, 시작점에서 방향으로 뻗은 고랑(깊은 안쪽 + 흙 둔덕 테두리 +
 *   바깥 금)을 그린다. 칸마다 난수로 가장자리가 들쭉날쭉해서 픽셀 초원과 결이 맞는다.
 * - 잠깐 남았다가(Lifetime) 끝 FadeTime 동안 흐려지며 사라진다. 판정과 무관하다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AGroundScar : public AActor
{
	GENERATED_BODY()

public:
	AGroundScar();

	virtual void Tick(float DeltaSeconds) override;

	void Init(const FVector& Start, const FVector& Direction, float GroundZ, float Length, float HalfWidth);

	// 시간에 맞춰 불투명도를 갱신한다 (Tick이 부르고, 테스트에서도 부른다)
	void Advance(float DeltaSeconds);

	float GetOpacity() const { return Opacity; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Plane;

	UPROPERTY(EditDefaultsOnly, Category = "Scar", meta = (ClampMin = "0.1", Units = "s"))
	float Lifetime = 4.f;

	UPROPERTY(EditDefaultsOnly, Category = "Scar", meta = (ClampMin = "0.05", Units = "s"))
	float FadeTime = 1.2f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	float Age = 0.f;
	float Opacity = 0.f;
};
