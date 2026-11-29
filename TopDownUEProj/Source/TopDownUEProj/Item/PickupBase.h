#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PickupBase.generated.h"

class AMeshBurst;
class APawn;
class UMaterialInterface;
class URotatingMovementComponent;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

/**
 * 아이템 공통: 회복약(AHealthPickup), 탄약(AAmmoPickup)의 부모.
 *
 * - "누가 무엇을 받는가"(CanApplyTo / ApplyTo)만 자식이 정하고, 나머지는 여기서 같이 처리한다.
 *   - 줍기: 플레이어가 조종하는 폰만. 받을 수 없으면(HP 가득, 탄 가득) 소모하지 않고 남는다.
 *   - 자석: 받을 수 있는 플레이어가 MagnetRadius 안에 오면 점점 빨라지며 빨려 간다.
 *     받을 수 없으면 끌려가지 않는다(가득 찬 채로 아이템을 쓸어 가지 않게).
 *   - 연출: 위아래로 둥둥 뜨고 천천히 돈다. 검은 외곽선으로 바닥과 구분된다.
 *   - 일정 시간 뒤 사라진다(아레나에 쌓이지 않게).
 * - 외곽선: 같은 메시를 조금 크게 한 번 더 그리되 뒷면만 검게 칠한다(인버티드 헐). 머티리얼 M_Outline이
 *   TwoSidedSign으로 앞면을 잘라 낸다. 텍스처나 포스트 프로세스가 필요 없고 아이템에만 적용된다.
 * - 상속은 아이템 액터 사이의 한 단계다. 캐릭터 상속 규칙(ATopDownCharacterBase 한 단계)과는 별개다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API APickupBase : public AActor
{
	GENERATED_BODY()

public:
	APickupBase();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/**
	 * Other가 주울 수 있으면 효과를 주고 아이템을 파괴한다. 겹침과 자석이 호출하며, 테스트에서도 직접 호출한다.
	 * @return 주웠으면 true. 대상이 아니거나 받을 수 없으면 false이고 아이템은 남는다.
	 */
	bool TryPickup(AActor* Other);

	// 자석이 지금 끌어당기는 중인지 (테스트용)
	bool IsBeingPulled() const { return bPulled; }

	// 자석·연출을 한 번 갱신한다. Tick이 부르고, 테스트에서도 직접 부른다.
	void UpdatePickup(float DeltaSeconds);

protected:
	virtual void BeginPlay() override;

	// 자식이 정한다: 이 폰이 지금 받을 수 있는가 / 실제로 준다(받았으면 true)
	virtual bool CanApplyTo(APawn* Pawn) const PURE_VIRTUAL(APickupBase::CanApplyTo, return false;);
	virtual bool ApplyTo(APawn* Pawn) PURE_VIRTUAL(APickupBase::ApplyTo, return false;);

	// 주웠을 때 이펙트/사운드를 BP에서 붙이는 이벤트. 이 직후 아이템이 파괴된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Pickup", meta = (DisplayName = "On Picked Up"))
	void ReceivePickedUp(AActor* Picker);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Trigger;

	// 둥둥 뜨는 연출을 위한 축 (메시와 외곽선이 함께 움직인다)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> FloatRoot;

	// 아이템 모양 (메시는 BP에서)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ItemMesh;

	// 검은 외곽선 (ItemMesh와 같은 메시를 조금 크게, 뒷면만)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> OutlineMesh;

	// 제자리 회전 연출. 엔진 컴포넌트라 따로 회전 코드를 쓰지 않아도 된다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<URotatingMovementComponent> Rotator;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	TObjectPtr<USoundBase> PickupSound;

	// 생긴 뒤 사라질 때까지의 시간(초). 0이면 사라지지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", Units = "s"))
	float Lifetime = 10.f;

	// 자석: 이 거리 안에 받을 수 있는 플레이어가 있으면 빨려 간다
	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Magnet", meta = (ClampMin = "0", Units = "cm"))
	float MagnetRadius = 320.f;

	// 빨려 가는 속도: 시작 속도와 초당 가속
	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Magnet", meta = (ClampMin = "0", Units = "cm/s"))
	float MagnetStartSpeed = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Magnet", meta = (ClampMin = "0"))
	float MagnetAcceleration = 2400.f;

	// 이 거리까지 끌려오면 바로 줍는다
	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Magnet", meta = (ClampMin = "0", Units = "cm"))
	float CollectDistance = 70.f;

	// 둥둥: 높이(cm)와 한 번 오르내리는 시간(초)
	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Visual", meta = (ClampMin = "0", Units = "cm"))
	float BobHeight = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Visual", meta = (ClampMin = "0.1", Units = "s"))
	float BobPeriod = 1.4f;

	// 외곽선 두께: 메시 크기 배율 (1.1 = 10% 크게)
	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Visual", meta = (ClampMin = "1"))
	float OutlineScale = 1.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Visual")
	TObjectPtr<UMaterialInterface> OutlineMaterial;

	// 떠 있는 동안 주기적으로 뿜는 이펙트 (불타는 탄약의 불씨). 비워 두면 없다.
	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Visual")
	TSubclassOf<AMeshBurst> AmbientEffectClass;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup|Visual", meta = (ClampMin = "0.02", Units = "s"))
	float AmbientEffectInterval = 0.12f;

private:
	UFUNCTION()
	void OnTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/**
	 * 겹쳐 있는 대상을 다시 확인한다. 가득 찬 채로 아이템 위에 서 있다가 거기서 맞으면 겹침이 새로 시작되지 않으므로
	 * 겹침 이벤트만으로는 줍지 못한다. 그래서 누군가 올라와 있는 동안 짧은 간격으로 다시 확인한다.
	 */
	void RecheckOverlaps();

	// 외곽선 메시를 ItemMesh에 맞춘다 (메시, 위치, 크기, 머티리얼)
	void SyncOutline();

	FTimerHandle RecheckTimer;
	float MagnetSpeed = 0.f;
	float BobTime = 0.f;
	float AmbientEffectTimer = 0.f;
	bool bPulled = false;
};
