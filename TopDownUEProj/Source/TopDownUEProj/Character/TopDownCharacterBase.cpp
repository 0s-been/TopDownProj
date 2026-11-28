#include "Character/TopDownCharacterBase.h"

#include "Combat/HealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

ATopDownCharacterBase::ATopDownCharacterBase()
{
	// 캐릭터 자체에는 매 프레임 할 일이 없다. 이동은 CharacterMovement가 따로 Tick한다.
	PrimaryActorTick.bCanEverTick = false;

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
}

void ATopDownCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	// 생성자 대신 BeginPlay에서 연결한다. BP에서 컴포넌트 설정을 바꿔도 안전하게 동작하게 하기 위해서다.
	HealthComponent->OnDeath.AddUniqueDynamic(this, &ThisClass::OnHealthDeath);
}

void ATopDownCharacterBase::OnHealthDeath(UHealthComponent* InHealthComponent, AController* Killer)
{
	HandleDeath(Killer);
}

void ATopDownCharacterBase::HandleDeath(AController* Killer)
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	// 이동을 멈춘 뒤 충돌을 끈다. 이동이 멈춰 있으므로 충돌을 꺼도 바닥 아래로 떨어지지 않는다.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ReceiveDeath(Killer);
}
