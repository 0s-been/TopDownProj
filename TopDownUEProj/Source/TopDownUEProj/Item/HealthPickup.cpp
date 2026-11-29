#include "Item/HealthPickup.h"

#include "TopDownUEProj.h"
#include "Combat/HealthComponent.h"
#include "GameFramework/Pawn.h"

bool AHealthPickup::CanApplyTo(APawn* Pawn) const
{
	const UHealthComponent* Health = Pawn ? Pawn->FindComponentByClass<UHealthComponent>() : nullptr;
	return Health && !Health->IsDead() && Health->GetHealth() < Health->GetMaxHealth();
}

bool AHealthPickup::ApplyTo(APawn* Pawn)
{
	UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
	// Heal은 사망 상태이거나 HP가 가득 차 있으면 0을 돌려준다. 그때는 소모하지 않고 남긴다.
	const float Healed = Health ? Health->Heal(HealAmount) : 0.f;
	if (Healed <= 0.f)
	{
		return false;
	}
	UE_LOG(LogTopDown, Log, TEXT("회복 아이템 획득: %s +%.0f (HP %.0f/%.0f)"),
		*Pawn->GetName(), Healed, Health->GetHealth(), Health->GetMaxHealth());
	return true;
}
