#include "Character/TopDownCharacterBase.h"

#include "Combat/HealthComponent.h"
#include "Combat/HitReactionComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UI/DamageNumberActor.h"
#include "UI/OverheadHealthWidget.h"

ATopDownCharacterBase::ATopDownCharacterBase()
{
	// 캐릭터 자체에는 매 프레임 할 일이 없다. 이동은 CharacterMovement가 따로 Tick한다.
	PrimaryActorTick.bCanEverTick = false;

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
	HitReaction = CreateDefaultSubobject<UHitReactionComponent>(TEXT("HitReaction"));

	// 머리 위 HP바. 화면 공간이라 카메라를 향하고 크기도 거리와 상관없이 일정하다.
	OverheadHealth = CreateDefaultSubobject<UWidgetComponent>(TEXT("OverheadHealth"));
	OverheadHealth->SetupAttachment(RootComponent);
	OverheadHealth->SetWidgetSpace(EWidgetSpace::Screen);
	OverheadHealth->SetRelativeLocation(FVector(0.f, 0.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 30.f));
	OverheadHealth->SetDrawSize(FVector2D(80.f, 10.f));
	OverheadHealth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OverheadHealth->SetGenerateOverlapEvents(false);
}

void ATopDownCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	// 생성자 대신 BeginPlay에서 연결한다. BP에서 컴포넌트 설정을 바꿔도 안전하게 동작하게 하기 위해서다.
	HealthComponent->OnDeath.AddUniqueDynamic(this, &ThisClass::OnHealthDeath);
	HealthComponent->OnDamaged.AddUniqueDynamic(this, &ThisClass::OnHealthDamaged);

	// 머리 위 HP바 위젯에 보여줄 HP를 알려 준다. (위젯은 컴포넌트 BeginPlay에서 이미 만들어져 있다)
	if (UOverheadHealthWidget* Widget = Cast<UOverheadHealthWidget>(OverheadHealth->GetUserWidgetObject()))
	{
		Widget->SetHealthComponent(HealthComponent);
	}
}

FLinearColor ATopDownCharacterBase::GetDamageNumberColor() const
{
	// 맞은 쪽이 플레이어면 "내가 맞음" = 빨강, 아니면 "내가 때림" = 노랑.
	// 적끼리는 서로 때리지 않으므로 적이 맞았다면 플레이어가 때린 것이다.
	return IsPlayerControlled() ? FLinearColor(1.f, 0.15f, 0.1f) : FLinearColor(1.f, 0.85f, 0.1f);
}

void ATopDownCharacterBase::OnHealthDamaged(UHealthComponent* InHealthComponent, const FDamageReceivedInfo& Info)
{
	if (!DamageNumberClass)
	{
		return;
	}

	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();

	// 산탄처럼 한 번에 여러 발이 맞으면 같은 숫자에 더한다. HANDOFF: "데미지 넘버도 합산한 값을 하나만 띄운다"
	if (ADamageNumberActor* Existing = LastDamageNumber.Get())
	{
		if (Now - LastDamageNumberTime <= DamageNumberMergeWindow && !Existing->IsActorBeingDestroyed())
		{
			Existing->AddAmount(Info.Damage);
			LastDamageNumberTime = Now;
			return;
		}
	}

	// 머리 위 HP바보다 조금 위에서 시작한다.
	const FVector Location = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADamageNumberActor* Number = World->SpawnActor<ADamageNumberActor>(DamageNumberClass, Location, FRotator::ZeroRotator, Params);
	if (Number)
	{
		Number->Show(Info.Damage, GetDamageNumberColor());
		LastDamageNumber = Number;
		LastDamageNumberTime = Now;
	}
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

	// 죽은 캐릭터의 HP바는 숨긴다.
	OverheadHealth->SetVisibility(false);

	if (DeathSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DeathSound, GetActorLocation());
	}

	ReceiveDeath(Killer);
}
