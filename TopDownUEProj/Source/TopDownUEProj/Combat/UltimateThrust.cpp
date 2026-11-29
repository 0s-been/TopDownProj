#include "Combat/UltimateThrust.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	void SetupVisual(UPrimitiveComponent* Component)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCastShadow(false);
		Component->SetCanEverAffectNavigation(false);
	}
}

AUltimateThrust::AUltimateThrust()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Root);
	SetupVisual(Beam);

	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	Core->SetupAttachment(Root);
	SetupVisual(Core);

	Rings = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rings"));
	Rings->SetupAttachment(Root);
	SetupVisual(Rings);
	Rings->SetUsingAbsoluteLocation(true);
	Rings->SetUsingAbsoluteRotation(true);
	Rings->SetUsingAbsoluteScale(true);
}

void AUltimateThrust::Init(const FVector& Start, const FVector& Direction, float Length)
{
	StartLocation = Start;
	Forward = Direction.GetSafeNormal().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal();
	BeamLength = FMath::Max(Length, 100.f);
	SetActorLocation(Start);

	Rings->ClearInstances();
	TArray<FTransform> Instances;
	const int32 Total = RingCount * CubesPerRing;
	Instances.Reserve(Total);
	for (int32 i = 0; i < Total; ++i)
	{
		Instances.Add(FTransform(FRotator::ZeroRotator, Start, FVector::ZeroVector));
	}
	Rings->AddInstances(Instances, false);

	Age = 0.f;
	Advance(0.f);
	SetLifeSpan(Duration + RingCount * RingDelayStep + RingLife + 0.1f);
}

int32 AUltimateThrust::GetRingCubeCount() const
{
	return Rings ? Rings->GetInstanceCount() : 0;
}

void AUltimateThrust::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void AUltimateThrust::Advance(float DeltaSeconds)
{
	Age += DeltaSeconds;

	// 광선: 앞으로 뻗어 나간 뒤 가늘어지며 사라진다. 기본 실린더는 높이 100(Z축)이라 Z를 진행 방향으로 돌린다.
	const float Extend = FMath::Clamp(Age / BeamExtendTime, 0.f, 1.f);
	const float Fade = FMath::Clamp((Age - BeamExtendTime) / FMath::Max(0.01f, Duration - BeamExtendTime), 0.f, 1.f);
	const float Thin = FMath::Square(1.f - Fade);
	const float CurrentLength = BeamLength * (1.f - FMath::Square(1.f - Extend));
	const FRotator AlongZ = FRotationMatrix::MakeFromZ(Forward).Rotator();
	const FVector Middle = StartLocation + Forward * (CurrentLength * 0.5f);
	for (UStaticMeshComponent* Part : { Beam.Get(), Core.Get() })
	{
		const float Radius = (Part == Beam.Get() ? BeamRadius : CoreRadius) * Thin;
		const bool bVisible = Radius > 0.5f && CurrentLength > 1.f;
		Part->SetVisibility(bVisible);
		if (bVisible)
		{
			Part->SetWorldLocationAndRotation(Middle, AlongZ);
			Part->SetWorldScale3D(FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, CurrentLength / 100.f));
		}
	}

	// 고리: 광선 축에 수직인 원 위의 큐브. 멀리 있는 고리일수록 늦게, 더 크게 퍼진다.
	const FVector AxisA = FVector::CrossProduct(Forward, FVector::UpVector).GetSafeNormal().IsNearlyZero()
		? FVector::RightVector : FVector::CrossProduct(Forward, FVector::UpVector).GetSafeNormal();
	const FVector AxisB = FVector::CrossProduct(AxisA, Forward).GetSafeNormal();
	int32 Index = 0;
	for (int32 k = 0; k < RingCount; ++k)
	{
		const float Distance = FirstRingDistance + RingSpacing * k;
		const float T = (Age - RingDelayStep * k) / RingLife;
		const bool bAlive = T >= 0.f && T < 1.f && Distance <= BeamLength;
		const float Ease = 1.f - FMath::Square(1.f - FMath::Clamp(T, 0.f, 1.f));
		const float Radius = FMath::Lerp(RingStartRadius, RingEndRadius, Ease) * (1.f + RingGrowthPerRing * k);
		const float Size = bAlive ? RingCubeSize * (1.f - FMath::Clamp(T, 0.f, 1.f)) : 0.f;
		const FVector Center = StartLocation + Forward * Distance;
		for (int32 c = 0; c < CubesPerRing; ++c, ++Index)
		{
			const float Angle = 2.f * PI * c / CubesPerRing;
			const FVector Offset = (AxisA * FMath::Cos(Angle) + AxisB * FMath::Sin(Angle)) * Radius;
			Rings->UpdateInstanceTransform(Index, FTransform(Forward.Rotation(), Center + Offset, FVector(Size / 100.f)), true, false, true);
		}
	}
	Rings->MarkRenderStateDirty();
}
