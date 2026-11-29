#pragma once

#include "CoreMinimal.h"
#include "Item/PickupBase.h"
#include "HealthPickup.generated.h"

/**
 * 회복 아이템(빨간 약이 든 유리병). 플레이어가 닿거나 자석으로 빨려 오면 HP를 회복하고 사라진다.
 *
 * - HP가 가득 차 있으면 먹지 않고 남는다(끌려오지도 않는다). 아이템이 헛되이 사라지지 않게 하기 위해서다.
 *   UHealthComponent::Heal이 실제 회복량을 돌려주므로 그 값이 0이면 소모하지 않는다.
 * - 어디에 언제 생길지는 GameMode가 정한다(적 사망 시 확률 드롭). 이 클래스는 "받는 규칙"만 가진다.
 * - 줍기·자석·둥둥·외곽선·수명은 APickupBase가 처리한다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AHealthPickup : public APickupBase
{
	GENERATED_BODY()

public:
	float GetHealAmount() const { return HealAmount; }

protected:
	virtual bool CanApplyTo(APawn* Pawn) const override;
	virtual bool ApplyTo(APawn* Pawn) override;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0"))
	float HealAmount = 25.f;
};
