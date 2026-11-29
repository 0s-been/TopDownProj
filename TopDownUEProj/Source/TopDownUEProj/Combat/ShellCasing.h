#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShellCasing.generated.h"

class AMeshBurst;
class USoundBase;
class UStaticMeshComponent;

/**
 * 샷건 탄피. 발사할 때 총 옆으로 튀어나와 돌면서 떨어지고, 바닥에서 몇 번 튀다가 눕는다. 잠시 뒤 작아지며 사라진다.
 *
 * - 물리 엔진 대신 직접 움직인다(중력 + 바닥 높이에서 튕김). 바닥이 평평한 아레나라 충분하고, 탄피 수십 개가
 *   쌓여도 물리 바디 비용이 들지 않는다. 충돌이 없어서 캐릭터나 적을 막지 않는다.
 * - 바닥에 처음 닿을 때 BounceSound(두 번째부터는 작고 높게), 날아가는 동안 SmokeTrailClass로 가는 연기를 남긴다.
 * - 생김새: 붉은 플라스틱 몸통(Body) + 황동 머리(Head). 탑다운 화면에서 보이도록 실제보다 크게 만든다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AShellCasing : public AActor
{
	GENERATED_BODY()

public:
	AShellCasing();

	virtual void Tick(float DeltaSeconds) override;

	void Init(const FVector& InVelocity, float InGroundZ);

	// 시간에 맞춰 움직인다 (Tick이 부르고, 테스트에서도 부른다)
	void Advance(float DeltaSeconds);

	bool IsResting() const { return bResting; }
	int32 GetBounceCount() const { return Bounces; }
	int32 GetSmokePuffCount() const { return SmokePuffs; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (Units = "cm/s"))
	float Gravity = -2200.f;

	// 튕길 때 남는 수직 속도 비율, 수평 속도 비율
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (ClampMin = "0", ClampMax = "1"))
	float Restitution = 0.38f;

	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (ClampMin = "0", ClampMax = "1"))
	float GroundFriction = 0.55f;

	// 이 속도보다 느리게 바닥에 닿으면 멈추고 눕는다
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (Units = "cm/s"))
	float RestSpeed = 90.f;

	// 탄피 두께의 절반 (바닥에서 이만큼 위에 눕는다)
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (Units = "cm"))
	float HalfThickness = 2.5f;

	// 날아가며 도는 속도 (초당 도)
	UPROPERTY(EditDefaultsOnly, Category = "Shell")
	float SpinDegreesPerSecond = 1080.f;

	// 바닥에 누운 뒤 남아 있는 시간, 그 뒤 작아지며 사라지는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (ClampMin = "0", Units = "s"))
	float RestLifetime = 4.f;

	UPROPERTY(EditDefaultsOnly, Category = "Shell", meta = (ClampMin = "0.05", Units = "s"))
	float ShrinkTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Shell|Sound")
	TObjectPtr<USoundBase> BounceSound;

	// ---- 연기 ----
	UPROPERTY(EditDefaultsOnly, Category = "Shell|Smoke")
	TSubclassOf<AMeshBurst> SmokeTrailClass;

	UPROPERTY(EditDefaultsOnly, Category = "Shell|Smoke", meta = (ClampMin = "0.01", Units = "s"))
	float SmokeInterval = 0.035f;

	// 막 튀어나온 탄피에서만 연기가 난다 (이 시간까지)
	UPROPERTY(EditDefaultsOnly, Category = "Shell|Smoke", meta = (ClampMin = "0", Units = "s"))
	float SmokeDuration = 0.6f;

private:
	FVector Velocity = FVector::ZeroVector;
	FVector SpinAxis = FVector::RightVector;
	float GroundZ = 0.f;
	float Age = 0.f;
	float RestAge = 0.f;
	float NextSmokeTime = 0.f;
	int32 Bounces = 0;
	int32 SmokePuffs = 0;
	bool bResting = false;
	FVector BaseScale = FVector::OneVector;
};
