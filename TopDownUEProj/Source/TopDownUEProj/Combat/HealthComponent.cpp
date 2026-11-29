#include "Combat/HealthComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"

UHealthComponent::UHealthComponent()
{
	// 이벤트(데미지, 회복)로만 동작하므로 Tick이 필요 없다.
	PrimaryComponentTick.bCanEverTick = false;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	// 초기값도 알린다. HUD가 이 컴포넌트의 BeginPlay보다 먼저 구독하면(PIE에서 HUD가 폰보다 먼저 BeginPlay됨)
	// 구독 시점에 읽은 값이 0이라, 알림이 없으면 첫 피격 전까지 HP가 0으로 보인다.
	OnHealthChanged.Broadcast(this, Health, MaxHealth, 0.f);

	if (AActor* Owner = GetOwner())
	{
		// 이 프로젝트의 모든 공격은 ApplyPointDamage를 쓴다.
		// OnTakeAnyDamage 대신 OnTakePointDamage에 연결하는 이유는, 넉백에 필요한
		// 맞은 방향(ShotFromDirection)과 맞은 위치가 함께 넘어오기 때문이다.
		Owner->OnTakePointDamage.AddDynamic(this, &ThisClass::HandleTakePointDamage);
	}
}

void UHealthComponent::InitializeHealth(float NewMaxHealth)
{
	MaxHealth = FMath::Max(1.f, NewMaxHealth);
	Health = MaxHealth;
	OnHealthChanged.Broadcast(this, Health, MaxHealth, 0.f);
}

float UHealthComponent::Heal(float Amount)
{
	if (Amount <= 0.f || IsDead())
	{
		return 0.f;
	}

	const float ActualHeal = FMath::Min(Amount, MaxHealth - Health);
	if (ActualHeal <= 0.f)
	{
		// 이미 HP가 가득 찬 상태
		return 0.f;
	}

	Health += ActualHeal;
	OnHealthChanged.Broadcast(this, Health, MaxHealth, ActualHeal);
	return ActualHeal;
}

bool UHealthComponent::IsInvincible() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < InvincibleUntilTime;
}

void UHealthComponent::GrantInvincibility(float Seconds)
{
	if (const UWorld* World = GetWorld())
	{
		InvincibleUntilTime = FMath::Max(InvincibleUntilTime, World->GetTimeSeconds() + Seconds);
	}
}

void UHealthComponent::HandleTakePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy,
	FVector HitLocation, UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection,
	const UDamageType* DamageType, AActor* DamageCauser)
{
	// 무적 시간이나 사망 후에 들어온 공격은 데미지와 연출 모두 무시한다.
	// 여기서 걸러서 OnDamaged를 호출하지 않으면 HitReactionComponent도 자연히 반응하지 않는다.
	if (Damage <= 0.f || IsDead() || IsInvincible())
	{
		return;
	}

	const float ActualDamage = FMath::Min(Damage, Health);
	Health -= ActualDamage;

	if (InvincibilityDuration > 0.f)
	{
		if (const UWorld* World = GetWorld())
		{
			InvincibleUntilTime = World->GetTimeSeconds() + InvincibilityDuration;
		}
	}

	FDamageReceivedInfo Info;
	Info.Damage = ActualDamage;
	Info.HitLocation = HitLocation;
	Info.ShotDirection = ShotFromDirection;
	Info.DamageTypeClass = DamageType ? DamageType->GetClass() : UDamageType::StaticClass();
	Info.DamageCauser = DamageCauser;
	Info.InstigatedBy = InstigatedBy;

	// 호출 순서: HP 변경 → 피격 → 사망
	// 사망 처리(액터 비활성화 등)가 앞의 연출 처리보다 먼저 실행되지 않게 하기 위해서다.
	OnHealthChanged.Broadcast(this, Health, MaxHealth, -ActualDamage);
	OnDamaged.Broadcast(this, Info);

	// ActualDamage를 남은 HP로 잘랐으므로, 치명타였다면 Health는 정확히 0이다.
	if (IsDead())
	{
		OnDeath.Broadcast(this, InstigatedBy);
	}
}
