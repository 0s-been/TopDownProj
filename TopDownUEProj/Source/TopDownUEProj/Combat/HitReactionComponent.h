#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HitReactionComponent.generated.h"

class AMeshBurst;
class UHealthComponent;
class UMaterialInstanceDynamic;
class USoundBase;
struct FDamageReceivedInfo;

/**
 * 피격 연출(타격감) 담당. HANDOFF 3-2.
 *
 * - HP 규칙은 HealthComponent, 피격 연출은 이 컴포넌트로 나눈다. 바뀌는 이유가 다르기 때문이다.
 *   HealthComponent의 OnDamaged를 구독하므로, 무적 시간 중의 공격(OnDamaged가 안 옴)에는 연출도 없다.
 * - 연출: 히트 플래시, 경직, 약한 넉백, 미세한 카메라 쉐이크, 피격 사운드.
 *   세기(넉백, 경직 시간, 쉐이크 클래스/배율)는 공격 종류별 UTopDownDamageType에서 읽는다.
 * - 산탄 중복 처리: MergeWindow(0.05초) 안에 들어온 피격은 연출을 한 번만 한다.
 *   데미지는 발마다 HealthComponent가 이미 적용했고, 연출만 묶는다. 데미지 숫자 합산과 같은 기준이다.
 * - 히트 플래시는 캐릭터 공용 머티리얼(M_Character)의 HitFlash 파라미터를 1로 올렸다가 FlashDuration 동안 0으로 내린다.
 *   같은 머티리얼의 Glow 파라미터는 적의 공격 준비(텔레그래프)에 쓴다.
 */
UCLASS(ClassGroup = (TopDown), meta = (BlueprintSpawnableComponent))
class TOPDOWNUEPROJ_API UHitReactionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHitReactionComponent();

	UFUNCTION(BlueprintPure, Category = "HitReaction")
	bool IsStaggered() const;

	// 적의 공격 준비 표시처럼 지속되는 발광. 0이면 끈다.
	void SetGlow(float Value);

	// 테스트와 디버그용
	float GetFlashAlpha() const { return FlashAlpha; }
	int32 GetReactionCount() const { return ReactionCount; }

	// 휘청: 지금 뒤로 젖혀진 각도(도), 젖히는 방향(맞은 방향, 수평). 맞은 뒤 Age초일 때의 각도 곡선.
	float GetCurrentLeanAngle() const;
	FVector GetLeanDirection() const { return LeanDirection; }
	float GetLeanAngleAt(float Age) const;

	// 휘청 자세를 지금 시각에 맞춰 몸 메시에 적용한다 (Tick이 부르고, 테스트에서도 부른다)
	void ApplyLean();

	static constexpr float MergeWindow = 0.05f;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 히트 플래시가 사라지는 시간(초). HANDOFF: "약 0.1초 동안 0으로 내린다"
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction", meta = (ClampMin = "0.01", Units = "s"))
	float FlashDuration = 0.1f;

	// 경직을 받을지. 적은 켜고, 플레이어는 끈다(HANDOFF: 플레이어 경직은 플레이 테스트 후 결정).
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction")
	bool bApplyStagger = true;

	// 경직 시간 배율. 엘리트처럼 무거운 적은 1보다 작게 둔다(경직이 짧음).
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction", meta = (ClampMin = "0"))
	float StaggerScale = 1.f;

	// 넉백 세기 배율. 무거운 적은 1보다 작게 둔다(덜 밀림).
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction", meta = (ClampMin = "0"))
	float KnockbackScale = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "HitReaction")
	bool bApplyKnockback = true;

	UPROPERTY(EditDefaultsOnly, Category = "HitReaction")
	TObjectPtr<USoundBase> HitSound;

	/**
	 * 휘청: 맞으면 몸 메시(BodyMesh)가 발을 축으로 맞은 방향(뒤)으로 젖혀졌다가 살짝 되튕기며 돌아온다.
	 * 스켈레탈 애니메이션이 없는 기본 도형 몸이라 절차적으로 만든다. 플레이어(조종 중인 폰)는 하지 않는다(요청: "맞은 적").
	 * 판정·이동과는 무관하고 메시만 기울인다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction|Lean", meta = (ClampMin = "0", Units = "deg"))
	float HitLeanAngle = 16.f;

	UPROPERTY(EditDefaultsOnly, Category = "HitReaction|Lean", meta = (ClampMin = "0.1", Units = "s"))
	float HitLeanDuration = 0.42f;

	// 기울일 컴포넌트 이름 (적 BP의 몸 메시)
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction|Lean")
	FName LeanComponentName = TEXT("BodyMesh");

	// 맞은 지점에 터뜨리는 이펙트 (불꽃 파편 + 섬광). 몸 표면의 맞은 쪽에서 때린 쪽으로 튄다.
	UPROPERTY(EditDefaultsOnly, Category = "HitReaction|Effect")
	TSubclassOf<AMeshBurst> HitEffectClass;

private:
	UFUNCTION()
	void HandleDamaged(UHealthComponent* Health, const FDamageReceivedInfo& Info);

	// 소유 액터의 메시 머티리얼을 다이내믹 인스턴스로 바꿔 둔다. 파라미터를 액터마다 따로 바꾸기 위해서다.
	void CacheMaterials();
	void SetScalarOnAll(FName Param, float Value);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	void StartLean(const FVector& Direction);

	TWeakObjectPtr<USceneComponent> LeanTarget;
	FTransform LeanBaseRelative = FTransform::Identity;
	FVector LeanDirection = FVector::ZeroVector;
	double LeanStartTime = -100.0;
	bool bLeanApplied = false;

	float FlashAlpha = 0.f;
	double StaggerUntil = 0.0;
	double LastReactionTime = -1.0;
	int32 ReactionCount = 0;
};
