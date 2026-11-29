#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MeshBurst.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * 작은 큐브 파티클을 한 번 터뜨리는 범용 이펙트 (피격 불꽃, 대시 먼지, 대시 바람 줄기).
 *
 * - Niagara 대신 InstancedStaticMesh로 만든다. 이 프로젝트의 다른 이펙트(산탄 폭발, 차징 알갱이)와 같은 방식이고,
 *   픽셀(복셀) 아트와 결이 맞으며, 파라미터가 C++/BP 프로퍼티라 MCP로 그대로 만들고 조정할 수 있다.
 *   Niagara 시스템은 MCP로 모듈 그래프를 짜야 해서 다루기 어렵고, 이 정도 효과에는 얻는 게 적다.
 * - 모양은 프로퍼티로만 정한다(개수, 속도, 원뿔 각도, 중력, 감속, 크기 변화, 늘이기). BP 하나가 효과 하나다.
 * - 판정과 무관하고 보여 주기만 한다. 충돌·그림자 없음.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AMeshBurst : public AActor
{
	GENERATED_BODY()

public:
	AMeshBurst();

	virtual void Tick(float DeltaSeconds) override;

	// Location에서 Direction 쪽 원뿔로 파티클을 터뜨린다.
	void Init(const FVector& Location, const FVector& Direction);

	/**
	 * 한 줄로 스폰 + Init. Class가 비어 있으면 nullptr.
	 * SizeMultiplier: 크기와 속도를 함께 키운다(큰 적의 사망 팝 등). Color: 주면 파티클 색(M_Character의 Color)을 바꾼다.
	 */
	static AMeshBurst* SpawnBurst(UWorld* World, TSubclassOf<AMeshBurst> Class, const FVector& Location, const FVector& Direction,
		float SizeMultiplier = 1.f, const FLinearColor* Color = nullptr);

	int32 GetParticleCount() const;
	float GetLifetime() const { return Lifetime; }
	float GetSizeMultiplier() const { return SizeMultiplier; }
	FLinearColor GetColor() const { return ParticleColor; }

	// 시간에 맞춰 파티클을 움직인다 (Tick이 부르고, 테스트에서도 부른다)
	void Advance(float DeltaSeconds);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Particles;

	// 두 번째 색의 파티클 (메시를 지정하면 파티클을 번갈아 나눠 그린다: 노랑 + 빨강 불똥처럼 두 색 섞기).
	// 인스턴스별 색 대신 컴포넌트를 하나 더 두는 이유: 공용 머티리얼(M_Character)을 고치지 않고 MI 하나로 색을 정할 수 있다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> AltParticles;

	// 터지는 순간의 섬광(구). 메시를 비워 두면 없다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Flash;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0"))
	int32 Count = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0.05", Units = "s"))
	float Lifetime = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm/s"))
	float SpeedMin = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm/s"))
	float SpeedMax = 800.f;

	// Direction을 중심으로 퍼지는 원뿔 반각
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float ConeAngle = 60.f;

	// 위쪽으로 더하는 속도 비율 (0 = 수평 원뿔 그대로)
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0"))
	float UpBias = 0.3f;

	// true면 원뿔을 수평면 안에서만 퍼뜨린다 (바닥 먼지, 바람 줄기)
	UPROPERTY(EditDefaultsOnly, Category = "Burst")
	bool bFlatCone = false;

	// 중력 가속도 (cm/s², 음수 = 아래로)
	UPROPERTY(EditDefaultsOnly, Category = "Burst")
	float Gravity = -1200.f;

	// 공기 저항: 초당 속도 감쇠율 (클수록 빨리 멈춘다)
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0"))
	float Drag = 3.f;

	// 시작 위치를 흩뿌리는 반경 (수평), 높이
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm"))
	float SpawnRadius = 5.f;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm"))
	float SpawnHeight = 5.f;

	// 선을 따라 흩뿌리기: Direction(수평) 방향 길이 SpawnAlongLength(가운데 기준), 옆으로 ±SpawnHalfWidth.
	// 대시 베기·필살기 풍압처럼 "경로를 따라 생기는 선들"에 쓴다. 0이면 쓰지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm"))
	float SpawnAlongLength = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm"))
	float SpawnHalfWidth = 0.f;

	// 크기(cm): 시작 → 끝 (끝을 0으로 두면 작아지며 사라진다)
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm"))
	float SizeStart = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0", Units = "cm"))
	float SizeEnd = 0.f;

	// 진행 방향으로 늘이는 배율 (1 = 정육면체, 8 = 가는 줄기). bAlignToVelocity일 때 의미가 있다
	UPROPERTY(EditDefaultsOnly, Category = "Burst", meta = (ClampMin = "0.1"))
	float Stretch = 1.f;

	/**
	 * 미리 정한 조각 크기 배율 목록. 비어 있지 않으면 Count 대신 이 개수만큼 만들고, i번째 조각 크기 = SizeStart x PresetSizes[i].
	 * 사망 팝처럼 "큰 조각 몇 개 + 작은 조각 여러 개"의 분포를 매번 계산하지 않고 고정해 두려고 쓴다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Burst")
	TArray<float> PresetSizes;

	UPROPERTY(EditDefaultsOnly, Category = "Burst")
	bool bAlignToVelocity = true;

	// 섬광: 이 시간 동안 커졌다 작아진다 (지름 cm)
	UPROPERTY(EditDefaultsOnly, Category = "Burst|Flash", meta = (ClampMin = "0", Units = "s"))
	float FlashTime = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Burst|Flash", meta = (ClampMin = "0", Units = "cm"))
	float FlashSize = 50.f;

private:
	struct FParticle
	{
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator;
		float SizeScale = 1.f;
		bool bAlt = false;
		int32 InstanceIndex = 0;
	};
	TArray<FParticle> ParticleData;
	FVector Origin = FVector::ZeroVector;
	float Age = 0.f;
	float SizeMultiplier = 1.f;
	FLinearColor ParticleColor = FLinearColor::White;
};
