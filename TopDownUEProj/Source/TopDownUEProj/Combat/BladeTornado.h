#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BladeTornado.generated.h"

class UDamageType;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMeshComponent;

/**
 * 칼날 용오름 (콤보 3타 회전 베기 뒤). 판정과 연출을 이 액터 하나가 맡는다.
 *
 * - 판정: 생성 위치 중심 원(Radius) 안에 TotalDamage를 TickCount번으로 나눠 Duration 동안 넣는다.
 *   위치는 생성 때 고정한다(플레이어가 움직여도 용오름은 그 자리에 남는다).
 * - 연출(ISM, Niagara 대신): 나선으로 돌며 솟구치는 칼날, 깔때기 모양으로 도는 바람 줄기, 바닥에서 뜯겨 빨려 올라가는 돌·흙.
 *   바닥에는 칼날이 회오리친 자국(M_BladeSwirl 평면)이 ScarLifetime 동안 남는다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ABladeTornado : public AActor
{
	GENERATED_BODY()

public:
	ABladeTornado();

	virtual void Tick(float DeltaSeconds) override;

	// Center는 바닥 높이가 아니라 캐릭터 중심. GroundZ에 자국을 깐다.
	void Init(AActor* InDamageCauser, AController* InInstigator, const FVector& Center, float GroundZ, float InRadius, float InTotalDamage);

	// 시간에 맞춰 판정·연출을 갱신한다 (Tick이 부르고, 테스트에서도 부른다)
	void Advance(float DeltaSeconds);

	int32 GetTicksDone() const { return TicksDone; }
	int32 GetTicksWithHit() const { return TicksWithHit; }
	float GetRadius() const { return Radius; }
	float GetScarOpacity() const { return ScarOpacity; }
	int32 GetVisibleBladeCount() const { return VisibleBlades; }
	int32 GetVisibleDebrisCount() const { return VisibleDebris; }

	static constexpr int32 TickCount = 5;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Blades;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Funnel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> DebrisRock;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> DebrisSoil;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Scar;

	// ---- 판정 ----
	// 회전 베기 뒤 용오름이 솟구치기까지 (회전 베기 0.18초가 다 돈 뒤)
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Damage", meta = (ClampMin = "0", Units = "s"))
	float StartDelay = 0.15f;

	// 틱 데미지 전체가 들어가는 시간 (TickCount틱이 이 안에 고르게)
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Damage", meta = (ClampMin = "0.05", Units = "s"))
	float Duration = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Damage")
	TSubclassOf<UDamageType> DamageType;

	// ---- 모양 ----
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "10", Units = "cm"))
	float Height = 900.f;

	// 바닥 쪽 반지름 = Radius x BottomRadiusRatio, 위쪽 = Radius x TopRadiusRatio (깔때기)
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "0"))
	float BottomRadiusRatio = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "0"))
	float TopRadiusRatio = 1.05f;

	// 솟구치며 다 퍼지는 시간, 마지막에 흩어지는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "0.01", Units = "s"))
	float GrowTime = 0.12f;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "0.01", Units = "s"))
	float DissipateTime = 0.35f;

	// 회전 속도 (초당 회전수). 위로 갈수록 느리게(SpinFalloff) 돈다.
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "0"))
	float SpinRevsPerSecond = 2.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Shape", meta = (ClampMin = "0", ClampMax = "1"))
	float SpinFalloff = 0.45f;

	// ---- 칼날 ----
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Blades", meta = (ClampMin = "0"))
	int32 BladeCount = 42;

	// 칼날 크기 (길이, 폭, 두께) cm. 기본 큐브(100cm)를 이 크기로 늘린다.
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Blades")
	FVector BladeSize = FVector(130.f, 16.f, 4.f);

	// 칼날이 바닥에서 꼭대기까지 오르는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Blades", meta = (ClampMin = "0.05", Units = "s"))
	float BladeRiseTime = 0.45f;

	// ---- 바람 줄기 ----
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Funnel", meta = (ClampMin = "0"))
	int32 FunnelStreakCount = 90;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Funnel")
	FVector StreakSize = FVector(170.f, 9.f, 9.f);

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Funnel", meta = (ClampMin = "0.05", Units = "s"))
	float StreakRiseTime = 0.7f;

	// ---- 잔해 ----
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Debris", meta = (ClampMin = "0"))
	int32 DebrisPerMaterial = 22;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Debris", meta = (ClampMin = "1", Units = "cm"))
	float DebrisMinSize = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Debris", meta = (ClampMin = "1", Units = "cm"))
	float DebrisMaxSize = 34.f;

	// 바닥에서 뜯겨 꼭대기 근처까지 빨려 올라가는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Debris", meta = (ClampMin = "0.05", Units = "s"))
	float DebrisRiseTime = 0.8f;

	// ---- 바닥 자국 ----
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Scar", meta = (ClampMin = "0.1", Units = "s"))
	float ScarLifetime = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Scar", meta = (ClampMin = "0.05", Units = "s"))
	float ScarFadeTime = 1.f;

	// ---- 사운드 ----
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Sound")
	TObjectPtr<USoundBase> TornadoSound;

	// 벤 적이 있는 틱마다 내는 짧은 칼날 소리 (없으면 안 낸다)
	UPROPERTY(EditDefaultsOnly, Category = "Tornado|Sound")
	TObjectPtr<USoundBase> TickHitSound;

private:
	void ApplyTick();
	void UpdateVisuals();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScarMaterial;

	TWeakObjectPtr<AActor> DamageCauser;
	TWeakObjectPtr<AController> InstigatorController;

	FVector CenterLocation = FVector::ZeroVector;
	float FloorZ = 0.f;
	float Radius = 570.f;
	float TotalDamage = 40.f;
	float Age = 0.f;
	bool bSoundPlayed = false;
	int32 TicksDone = 0;
	int32 TicksWithHit = 0;
	float ScarOpacity = 0.f;
	int32 VisibleBlades = 0;
	int32 VisibleDebris = 0;
};
