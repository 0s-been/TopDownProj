#include "Item/HealthPickup.h"

#include "TopDownUEProj.h"
#include "Combat/HealthComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "TimerManager.h"

AHealthPickup::AHealthPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	// Pawn과만 겹침을 감지한다. 다른 것과는 충돌하지 않으므로 탄이나 공격 판정에 걸리지 않는다.
	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(60.f);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	RootComponent = Trigger;

	Rotator = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Rotator"));
	Rotator->RotationRate = FRotator(0.f, 120.f, 0.f);

	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnTriggerOverlap);
}

void AHealthPickup::BeginPlay()
{
	Super::BeginPlay();

	if (Lifetime > 0.f)
	{
		SetLifeSpan(Lifetime);
	}
}

bool AHealthPickup::TryPickup(AActor* Other)
{
	const APawn* Pawn = Cast<APawn>(Other);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return false;
	}

	UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
	if (!Health)
	{
		return false;
	}

	// Heal은 사망 상태이거나 HP가 가득 차 있으면 0을 돌려준다. 그때는 소모하지 않고 남긴다.
	const float Healed = Health->Heal(HealAmount);
	if (Healed <= 0.f)
	{
		return false;
	}

	UE_LOG(LogTopDown, Log, TEXT("회복 아이템 획득: %s +%.0f (HP %.0f/%.0f)"),
		*Other->GetName(), Healed, Health->GetHealth(), Health->GetMaxHealth());
	ReceivePickedUp(Other, Healed);
	Destroy();
	return true;
}

void AHealthPickup::OnTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (TryPickup(OtherActor))
	{
		return;
	}

	// 폰이 올라왔는데 못 주웠다면 올라와 있는 동안 다시 확인한다.
	// "플레이어가 조종하는 폰"인지는 여기서 보지 않는다. 겹침은 빙의보다 먼저 일어날 수 있기 때문이다.
	// (예: 아이템 위에서 플레이어가 스폰되면, 겹침 순간에는 아직 컨트롤러가 없다 → PIE에서 실제로 겪음)
	// 누가 주울 수 있는지는 TryPickup이 판단한다.
	if (Cast<APawn>(OtherActor) && !GetWorldTimerManager().IsTimerActive(RecheckTimer))
	{
		GetWorldTimerManager().SetTimer(RecheckTimer, this, &ThisClass::RecheckOverlaps, 0.25f, true);
	}
}

void AHealthPickup::RecheckOverlaps()
{
	TArray<AActor*> Overlapping;
	Trigger->GetOverlappingActors(Overlapping, APawn::StaticClass());

	for (AActor* Actor : Overlapping)
	{
		if (TryPickup(Actor))
		{
			return; // 주웠으면 파괴되므로 더 할 일이 없다
		}
	}

	// 아무 폰도 올라와 있지 않으면 확인을 멈춘다.
	if (Overlapping.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(RecheckTimer);
	}
}
