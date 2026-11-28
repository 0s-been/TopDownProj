#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HealthPickup.generated.h"

class URotatingMovementComponent;
class USphereComponent;

/**
 * 회복 아이템. 플레이어가 닿으면 HP를 회복하고 사라진다.
 *
 * - HP가 가득 차 있으면 먹지 않고 남는다. 아이템이 헛되이 사라지지 않게 하기 위해서다.
 *   UHealthComponent::Heal이 실제 회복량을 돌려주므로 그 값이 0이면 소모하지 않는다.
 * - 플레이어가 조종하는 폰만 줍는다. 적은 지나가도 줍지 않는다.
 * - 아레나에 쌓이지 않도록 일정 시간 뒤 사라진다.
 * - 어디에 언제 생길지는 GameMode가 정한다(적 사망 시 확률 드롭). 이 클래스는 "줍는 규칙"만 가진다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AHealthPickup : public AActor
{
	GENERATED_BODY()

public:
	AHealthPickup();

	/**
	 * Other가 주울 수 있으면 회복시키고 아이템을 파괴한다. 겹침 이벤트가 호출하며, 테스트에서도 직접 호출한다.
	 * @return 회복시켰으면 true. 대상이 아니거나(적 등) HP가 가득 차서 회복량이 0이면 false이고 아이템은 남는다.
	 */
	bool TryPickup(AActor* Other);

	float GetHealAmount() const { return HealAmount; }

protected:
	virtual void BeginPlay() override;

	// 주웠을 때 이펙트/사운드를 BP에서 붙이는 이벤트. 이 직후 아이템이 파괴된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Pickup", meta = (DisplayName = "On Picked Up"))
	void ReceivePickedUp(AActor* Picker, float HealedAmount);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Trigger;

	// 제자리 회전 연출. 엔진 컴포넌트라 따로 Tick 코드를 쓰지 않아도 된다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<URotatingMovementComponent> Rotator;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0"))
	float HealAmount = 25.f;

	// 생긴 뒤 사라질 때까지의 시간(초). 0이면 사라지지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", Units = "s"))
	float Lifetime = 10.f;

private:
	UFUNCTION()
	void OnTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/**
	 * 겹쳐 있는 대상을 다시 확인한다.
	 * HP가 가득 찬 채로 아이템 위에 서 있다가 거기서 맞으면, 겹침이 새로 시작되지 않으므로
	 * 겹침 이벤트만으로는 줍지 못한다. 그래서 누군가 올라와 있는 동안 짧은 간격으로 다시 확인한다.
	 * 겹친 폰이 없으면 타이머를 멈춘다. (빙의 전에 겹칠 수 있으므로 플레이어 여부는 TryPickup이 본다)
	 */
	void RecheckOverlaps();

	FTimerHandle RecheckTimer;
};
