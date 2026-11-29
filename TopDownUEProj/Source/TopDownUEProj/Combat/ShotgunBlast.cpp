#include "Combat/ShotgunBlast.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName ApexParam(TEXT("Apex"));
	const FName DirParam(TEXT("Dir"));
	const FName RadiusParam(TEXT("Radius"));
	const FName CosHalfParam(TEXT("CosHalf"));
	const FName ExpandParam(TEXT("Expand"));
	const FName OpacityParam(TEXT("Opacity"));
}

AShotgunBlast::AShotgunBlast()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Wave = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wave"));
	Wave->SetupAttachment(Root);
	Wave->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wave->SetCastShadow(false);
	Wave->SetCanEverAffectNavigation(false);

	Sparks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(Root);
	Sparks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sparks->SetCastShadow(false);
	Sparks->SetCanEverAffectNavigation(false);
	// 파편 위치는 월드 좌표로 계산해서 넣는다
	Sparks->SetUsingAbsoluteLocation(true);
	Sparks->SetUsingAbsoluteRotation(true);
	Sparks->SetUsingAbsoluteScale(true);
}

void AShotgunBlast::Init(const FVector& Apex, const FVector& Direction, float Radius, float HalfAngleDeg)
{
	Origin = Apex;
	const FVector Dir = Direction.GetSafeNormal2D();

	// 평면(기본 Plane 100x100)을 꼭짓점 중심으로 부채꼴이 다 들어가게 키운다. 모양은 머티리얼이 자른다.
	Wave->SetWorldLocation(Apex);
	Wave->SetWorldRotation(FRotator::ZeroRotator);
	Wave->SetWorldScale3D(FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, 1.f));
	WaveMaterial = Wave->CreateDynamicMaterialInstance(0);
	if (WaveMaterial)
	{
		WaveMaterial->SetVectorParameterValue(ApexParam, FLinearColor(Apex.X, Apex.Y, Apex.Z, 0.f));
		WaveMaterial->SetVectorParameterValue(DirParam, FLinearColor(Dir.X, Dir.Y, 0.f, 0.f));
		WaveMaterial->SetScalarParameterValue(RadiusParam, Radius);
		WaveMaterial->SetScalarParameterValue(CosHalfParam, FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg)));
		WaveMaterial->SetScalarParameterValue(ExpandParam, 0.f);
		WaveMaterial->SetScalarParameterValue(OpacityParam, 1.f);
	}

	// 파편: 부채꼴 안쪽 방향으로, 끝까지 날아갈 만한 속도로
	Sparks->ClearInstances();
	SparkData.Reset();
	for (int32 i = 0; i < SparkCount; ++i)
	{
		const float Angle = FMath::FRandRange(-HalfAngleDeg, HalfAngleDeg);
		const float Speed = Radius / Lifetime * FMath::FRandRange(0.6f, 1.3f);
		FSpark Spark;
		Spark.Velocity = Dir.RotateAngleAxis(Angle, FVector::UpVector) * Speed + FVector(0, 0, FMath::FRandRange(100.f, 300.f));
		Spark.Spin = FMath::FRandRange(-720.f, 720.f);
		SparkData.Add(Spark);
		Sparks->AddInstance(FTransform(FRotator::ZeroRotator, Apex, FVector(SparkScale)), true);
	}

	Age = 0.f;
	SetLifeSpan(Lifetime);
}

int32 AShotgunBlast::GetSparkCount() const
{
	return Sparks ? Sparks->GetInstanceCount() : 0;
}

void AShotgunBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	const float Expand = FMath::Clamp(Age / ExpandTime, 0.f, 1.f);
	// 빠르게 퍼지고(ease-out) 퍼진 뒤 사라진다
	const float EasedExpand = 1.f - FMath::Square(1.f - Expand);
	const float Opacity = Age <= ExpandTime ? 1.f : FMath::Clamp(1.f - (Age - ExpandTime) / FMath::Max(0.01f, Lifetime - ExpandTime), 0.f, 1.f);
	if (WaveMaterial)
	{
		WaveMaterial->SetScalarParameterValue(ExpandParam, EasedExpand);
		WaveMaterial->SetScalarParameterValue(OpacityParam, Opacity);
	}

	const float Life = FMath::Clamp(Age / Lifetime, 0.f, 1.f);
	for (int32 i = 0; i < SparkData.Num(); ++i)
	{
		// 공기 저항처럼 점점 느려지는 위치: v * t * (1 - t/2)
		const float T = Age;
		const FVector Location = Origin + SparkData[i].Velocity * T * (1.f - 0.5f * Life);
		const FRotator Rotation(SparkData[i].Spin * T, SparkData[i].Spin * T * 0.7f, 0.f);
		const float Scale = SparkScale * (1.f - Life);
		Sparks->UpdateInstanceTransform(i, FTransform(Rotation, Location, FVector(Scale)), true, i == SparkData.Num() - 1, true);
	}
}
