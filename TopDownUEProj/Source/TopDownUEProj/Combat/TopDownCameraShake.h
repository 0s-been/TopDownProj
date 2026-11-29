#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "TopDownCameraShake.generated.h"

/**
 * 타격 카메라 쉐이크 (HANDOFF 3-2: "아주 미세한 카메라 쉐이크").
 *
 * - Perlin Noise 패턴을 루트로 쓴다. 사인파보다 불규칙해서 "툭 치는" 느낌이 난다.
 * - 진폭은 아주 작게, 시간은 짧게 둔다. 세기 차이(때릴 때 < 맞을 때)는 DamageType의 CameraShakeScale로 준다.
 * - 수치를 C++ 생성자에 두는 이유: 쉐이크 패턴은 인스턴스드 서브오브젝트라 MCP로 BP에서 다루기 어렵고,
 *   코드로 두면 테스트로 확인할 수 있다. 세기 조정은 DamageType의 배율로 충분하다.
 */
UCLASS()
class TOPDOWNUEPROJ_API UTopDownHitShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UTopDownHitShake(const FObjectInitializer& ObjectInitializer);

	static constexpr float ShakeDuration = 0.15f;
};
