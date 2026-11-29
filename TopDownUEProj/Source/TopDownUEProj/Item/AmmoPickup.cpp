#include "Item/AmmoPickup.h"

#include "TopDownUEProj.h"
#include "Character/PlayerCharacter.h"

bool AAmmoPickup::CanApplyTo(APawn* Pawn) const
{
	const APlayerCharacter* Player = Cast<APlayerCharacter>(Pawn);
	return Player && Player->CanAct() && (IsBurning() || Player->CanAcceptShotgunAmmo());
}

bool AAmmoPickup::ApplyTo(APawn* Pawn)
{
	APlayerCharacter* Player = Cast<APlayerCharacter>(Pawn);
	if (Player && IsBurning())
	{
		Player->StartShotgunBurning(BurningDuration);
		UE_LOG(LogTopDown, Log, TEXT("불타는 탄약 획득: %.1f초 동안 재장전 없음"), BurningDuration);
		return true;
	}
	if (!Player || !Player->AddShotgunAmmo(AmmoAmount))
	{
		return false;
	}
	UE_LOG(LogTopDown, Log, TEXT("탄약 아이템 획득: 탄 %d/2"), Player->GetShotgunAmmo());
	return true;
}
