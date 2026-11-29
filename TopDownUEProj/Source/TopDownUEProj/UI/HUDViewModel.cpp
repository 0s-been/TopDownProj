#include "UI/HUDViewModel.h"

#include "Character/PlayerCharacter.h"
#include "Character/UltimateComponent.h"
#include "Combat/HealthComponent.h"
#include "Game/TopDownGameState.h"

void UHUDViewModel::BindPlayer(APlayerCharacter* Player)
{
	UHealthComponent* NewHealth = Player ? Player->GetHealthComponent() : nullptr;
	if (BoundHealth.Get() == NewHealth)
	{
		return;
	}

	if (UHealthComponent* Old = BoundHealth.Get())
	{
		Old->OnHealthChanged.RemoveDynamic(this, &ThisClass::HandleHealthChanged);
	}
	BoundHealth = NewHealth;

	if (NewHealth)
	{
		NewHealth->OnHealthChanged.AddUniqueDynamic(this, &ThisClass::HandleHealthChanged);
		SetHealth(NewHealth->GetHealth(), NewHealth->GetMaxHealth());
	}
}

void UHUDViewModel::BindGameState(ATopDownGameState* GameState)
{
	if (BoundGameState.Get() == GameState)
	{
		return;
	}

	if (ATopDownGameState* Old = BoundGameState.Get())
	{
		Old->OnKillCountChanged.RemoveDynamic(this, &ThisClass::HandleKillCountChanged);
	}
	BoundGameState = GameState;

	if (GameState)
	{
		GameState->OnKillCountChanged.AddUniqueDynamic(this, &ThisClass::HandleKillCountChanged);
		UE_MVVM_SET_PROPERTY_VALUE(KillCount, GameState->GetKillCount());
	}
}

void UHUDViewModel::UpdateCooldowns(const APlayerCharacter* Player)
{
	if (!Player)
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(DashCooldownRemaining, Player->GetSkillCooldownRemaining(EPlayerSkill::Dash));
	UE_MVVM_SET_PROPERTY_VALUE(DashCooldownRatio, Player->GetSkillCooldownRatio(EPlayerSkill::Dash));
	UE_MVVM_SET_PROPERTY_VALUE(ShotgunCooldownRemaining, Player->GetSkillCooldownRemaining(EPlayerSkill::Shotgun));
	UE_MVVM_SET_PROPERTY_VALUE(ShotgunCooldownRatio, Player->GetSkillCooldownRatio(EPlayerSkill::Shotgun));
	if (const UUltimateComponent* Ultimate = Player->GetUltimate())
	{
		UE_MVVM_SET_PROPERTY_VALUE(UltimateRatio, Ultimate->GetChargeRatio());
		UE_MVVM_SET_PROPERTY_VALUE(bUltimateReady, Ultimate->IsReady());
	}
}

void UHUDViewModel::HandleHealthChanged(UHealthComponent* Health, float NewHealth, float NewMaxHealth, float Delta)
{
	SetHealth(NewHealth, NewMaxHealth);
}

void UHUDViewModel::HandleKillCountChanged(int32 NewKillCount)
{
	UE_MVVM_SET_PROPERTY_VALUE(KillCount, NewKillCount);
}

void UHUDViewModel::SetHealth(float NewHealth, float NewMaxHealth)
{
	UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, NewMaxHealth);
	UE_MVVM_SET_PROPERTY_VALUE(CurrentHealth, NewHealth);
	UE_MVVM_SET_PROPERTY_VALUE(HealthPercent, NewMaxHealth > 0.f ? NewHealth / NewMaxHealth : 0.f);
}
