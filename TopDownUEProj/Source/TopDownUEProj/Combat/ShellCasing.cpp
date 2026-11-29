#include "Combat/ShellCasing.h"

#include "Combat/MeshBurst.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	void SetupShellPart(UStaticMeshComponent* Part)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetCanEverAffectNavigation(false);
	}
}

AShellCasing::AShellCasing()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 몸통은 X축으로 긴 상자(길이 12, 굵기 5). 머리는 한쪽 끝의 황동 테.
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeScale3D(FVector(0.1f, 0.05f, 0.05f));
	Body->SetRelativeLocation(FVector(1.f, 0.f, 0.f));
	SetupShellPart(Body);

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Root);
	Head->SetRelativeScale3D(FVector(0.03f, 0.056f, 0.056f));
	Head->SetRelativeLocation(FVector(-5.5f, 0.f, 0.f));
	SetupShellPart(Head);
}

void AShellCasing::Init(const FVector& InVelocity, float InGroundZ)
{
	Velocity = InVelocity;
	GroundZ = InGroundZ;
	// 튀어나가는 방향에 수직인 축으로 뒹군다
	SpinAxis = FVector::CrossProduct(FVector::UpVector, InVelocity.GetSafeNormal2D()).GetSafeNormal();
	if (SpinAxis.IsNearlyZero())
	{
		SpinAxis = FVector::RightVector;
	}
	BaseScale = GetActorScale3D();
	Age = 0.f;
	RestAge = 0.f;
	NextSmokeTime = 0.f;
	Bounces = 0;
	SmokePuffs = 0;
	bResting = false;
	SetLifeSpan(10.f);
}

void AShellCasing::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void AShellCasing::Advance(float DeltaSeconds)
{
	Age += DeltaSeconds;

	if (bResting)
	{
		RestAge += DeltaSeconds;
		const float Shrink = FMath::Clamp((RestAge - RestLifetime) / ShrinkTime, 0.f, 1.f);
		if (Shrink >= 1.f)
		{
			Destroy();
			return;
		}
		SetActorScale3D(BaseScale * (1.f - Shrink));
		return;
	}

	// 날아가며 가는 연기를 남긴다 (막 튀어나왔을 때만)
	UWorld* World = GetWorld();
	if (World && SmokeTrailClass && Age <= SmokeDuration && Age >= NextSmokeTime)
	{
		NextSmokeTime = Age + SmokeInterval;
		AMeshBurst::SpawnBurst(World, SmokeTrailClass, GetActorLocation(), FVector::UpVector);
		++SmokePuffs;
	}

	Velocity.Z += Gravity * DeltaSeconds;
	FVector Location = GetActorLocation() + Velocity * DeltaSeconds;
	AddActorWorldRotation(FQuat(SpinAxis, FMath::DegreesToRadians(SpinDegreesPerSecond * DeltaSeconds)));

	const float Floor = GroundZ + HalfThickness;
	if (Location.Z <= Floor && Velocity.Z < 0.f)
	{
		Location.Z = Floor;
		const float ImpactSpeed = -Velocity.Z;
		++Bounces;
		if (BounceSound)
		{
			// 첫 번째 "탁"이 가장 크고, 튈수록 작고 높아진다 ("탁, 타닥")
			const float Volume = FMath::Clamp(ImpactSpeed / 600.f, 0.25f, 1.f) / Bounces;
			const float Pitch = 0.92f + 0.08f * Bounces + FMath::FRandRange(-0.05f, 0.05f);
			UGameplayStatics::PlaySoundAtLocation(this, BounceSound, Location, Volume, Pitch);
		}
		Velocity.Z = ImpactSpeed * Restitution;
		Velocity.X *= GroundFriction;
		Velocity.Y *= GroundFriction;
		SpinDegreesPerSecond *= 0.5f;
		if (Velocity.Z < RestSpeed)
		{
			// 멈춰서 바닥에 눕는다: 긴 축을 바닥과 나란히, 방향만 남긴다
			bResting = true;
			Velocity = FVector::ZeroVector;
			SetActorLocation(Location);
			SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
			return;
		}
	}
	SetActorLocation(Location);
}
