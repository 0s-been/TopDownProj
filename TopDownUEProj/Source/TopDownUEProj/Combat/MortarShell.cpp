#include "Combat/MortarShell.h"

#include "Combat/AreaIndicator.h"
#include "Combat/HealthComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AMortarShell::AMortarShell()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
}

void AMortarShell::Launch(const FVector& Start, const FVector& Target, float FlightTime, float Radius, float Damage,
	TSubclassOf<UDamageType> DamageType, TSubclassOf<AAreaIndicator> IndicatorClass)
{
	StartLocation = Start;
	TargetLocation = Target;
	Flight = FMath::Max(0.1f, FlightTime);
	BlastRadius = Radius;
	BlastDamage = Damage;
	BlastDamageType = DamageType;
	AreaIndicatorClass = IndicatorClass;
	ArcHeight = FMath::Max(300.f, FVector::Dist2D(Start, Target) * ArcHeightRatio);
	LaunchTime = GetWorld()->GetTimeSeconds();
	SetActorLocation(Start);

	// 떨어질 자리 예고: 비행 시간 동안 차오르는 원. 다 차는 순간 폭발한다.
	if (AAreaIndicator* Indicator = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
	{
		Indicator->ShowCircle(Target, Target.Z, Radius, Flight, EAreaIndicatorMode::Telegraph, TelegraphColor);
	}
}

void AMortarShell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateFlight();
}

void AMortarShell::UpdateFlight()
{
	if (bExploded)
	{
		return;
	}
	const float T = static_cast<float>(GetWorld()->GetTimeSeconds() - LaunchTime) / Flight;
	if (T >= 1.f)
	{
		Explode();
		return;
	}
	// 직선 이동 + 포물선 높이 (가운데에서 가장 높다)
	const FVector Ground = FMath::Lerp(StartLocation, TargetLocation, T);
	SetActorLocation(Ground + FVector(0.f, 0.f, ArcHeight * 4.f * T * (1.f - T)));
}

void AMortarShell::Explode()
{
	bExploded = true;
	UWorld* World = GetWorld();

	// 원 안의 플레이어에게 데미지. 바깥으로 밀어낸다.
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MortarBlast), false, this);
	World->OverlapMultiByObjectType(Overlaps, TargetLocation, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(BlastRadius + 150.f), Params);
	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		APawn* Pawn = Cast<APawn>(Overlap.GetActor());
		if (!Pawn || !Pawn->IsPlayerControlled() || Hit.Contains(Pawn))
		{
			continue;
		}
		const UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
		if (!Health || Health->IsDead() || FVector::Dist2D(Pawn->GetActorLocation(), TargetLocation) > BlastRadius + Pawn->GetSimpleCollisionRadius())
		{
			continue;
		}
		Hit.Add(Pawn);
		FVector Direction = (Pawn->GetActorLocation() - TargetLocation).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			Direction = FVector::ForwardVector;
		}
		const FHitResult HitResult(Pawn, nullptr, Pawn->GetActorLocation(), -Direction);
		UGameplayStatics::ApplyPointDamage(Pawn, BlastDamage, Direction, HitResult, GetInstigatorController(), this, BlastDamageType);
	}

	if (AAreaIndicator* Flash = AAreaIndicator::Spawn(World, AreaIndicatorClass))
	{
		Flash->ShowCircle(TargetLocation, TargetLocation.Z, BlastRadius, 0.3f, EAreaIndicatorMode::Flash, ExplosionColor);
	}
	if (ExplodeSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExplodeSound, TargetLocation);
	}
	Destroy();
}
