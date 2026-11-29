#include "Combat/GroundScar.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName OriginParam(TEXT("Origin"));
	const FName DirParam(TEXT("Dir"));
	const FName LengthParam(TEXT("Length"));
	const FName HalfWidthParam(TEXT("HalfWidth"));
	const FName OpacityParam(TEXT("Opacity"));
}

AGroundScar::AGroundScar()
{
	PrimaryActorTick.bCanEverTick = true;

	Plane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plane"));
	RootComponent = Plane;
	Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plane->SetGenerateOverlapEvents(false);
	Plane->SetCastShadow(false);
	Plane->SetCanEverAffectNavigation(false);
}

void AGroundScar::Init(const FVector& Start, const FVector& Direction, float GroundZ, float Length, float HalfWidth)
{
	const FVector Dir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();
	// 바닥보다 살짝 위(범위 표시보다는 아래), 고랑 + 테두리 + 금이 다 들어가게 폭을 넉넉히
	const FVector Origin(Start.X, Start.Y, GroundZ + 2.f);
	SetActorTransform(FTransform(FRotator(0.f, Dir.Rotation().Yaw, 0.f), Origin + Dir * (Length * 0.5f),
		FVector(FMath::Max(Length, 1.f) / 100.f, HalfWidth * 2.f * 1.9f / 100.f, 1.f)));

	Material = Plane->CreateDynamicMaterialInstance(0);
	if (Material)
	{
		Material->SetVectorParameterValue(OriginParam, FLinearColor(Origin.X, Origin.Y, Origin.Z, 0.f));
		Material->SetVectorParameterValue(DirParam, FLinearColor(Dir.X, Dir.Y, 0.f, 0.f));
		Material->SetScalarParameterValue(LengthParam, Length);
		Material->SetScalarParameterValue(HalfWidthParam, HalfWidth);
	}
	Age = 0.f;
	Advance(0.f);
	SetLifeSpan(Lifetime + 0.1f);
}

void AGroundScar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void AGroundScar::Advance(float DeltaSeconds)
{
	Age += DeltaSeconds;
	// 순식간에 파이고(0.08초), 머물렀다가, 끝에서 흐려진다
	const float In = FMath::Clamp(Age / 0.08f, 0.f, 1.f);
	const float Out = 1.f - FMath::Clamp((Age - (Lifetime - FadeTime)) / FadeTime, 0.f, 1.f);
	Opacity = In * Out;
	if (Material)
	{
		Material->SetScalarParameterValue(OpacityParam, Opacity);
	}
}
