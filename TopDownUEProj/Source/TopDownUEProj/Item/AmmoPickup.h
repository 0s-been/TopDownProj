#pragma once

#include "CoreMinimal.h"
#include "Item/PickupBase.h"
#include "AmmoPickup.generated.h"

/**
 * 샷건 탄약 아이템.
 *
 * - 탄창이 가득(2발)이면 먹지 않고 남는다(끌려오지도 않는다).
 * - 1발이면 1발만 채우고 사라진다.
 * - 재장전 중(0발)이면 재장전을 바로 끝낸다(탄창 가득).
 *   규칙은 APlayerCharacter::AddShotgunAmmo가 가진다. 이 클래스는 "탄약을 준다"만 안다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AAmmoPickup : public APickupBase
{
	GENERATED_BODY()

protected:
	virtual bool CanApplyTo(APawn* Pawn) const override;
	virtual bool ApplyTo(APawn* Pawn) override;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "1"))
	int32 AmmoAmount = 1;

	/**
	 * 0보다 크면 "불타는 탄약": 먹으면 이 시간 동안 샷건을 재장전 없이 쏜다(APlayerCharacter::StartShotgunBurning).
	 * 탄창이 가득해도 먹는다. 일반 탄약과 같은 클래스에 값 하나로 둔 이유: 줍는 규칙·자석·외곽선이 같고
	 * 효과만 다르므로, BP 하나(BP_BurningAmmoPickup)에서 이 값과 모양만 바꾸면 된다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0", Units = "s"))
	float BurningDuration = 0.f;

public:
	bool IsBurning() const { return BurningDuration > 0.f; }
};
