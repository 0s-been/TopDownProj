#include "Combat/MeshBurst.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

AMeshBurst::AMeshBurst()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Particles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Particles"));
	Particles->SetupAttachment(Root);
	Particles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Particles->SetCastShadow(false);
	Particles->SetCanEverAffectNavigation(false);
	Particles->SetGenerateOverlapEvents(false);
	// 파티클 위치는 월드 좌표로 계산해서 넣는다
	Particles->SetUsingAbsoluteLocation(true);
	Particles->SetUsingAbsoluteRotation(true);
	Particles->SetUsingAbsoluteScale(true);

	AltParticles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("AltParticles"));
	AltParticles->SetupAttachment(Root);
	AltParticles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AltParticles->SetCastShadow(false);
	AltParticles->SetCanEverAffectNavigation(false);
	AltParticles->SetGenerateOverlapEvents(false);
	AltParticles->SetUsingAbsoluteLocation(true);
	AltParticles->SetUsingAbsoluteRotation(true);
	AltParticles->SetUsingAbsoluteScale(true);

	Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Root);
	Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flash->SetCastShadow(false);
	Flash->SetCanEverAffectNavigation(false);
	Flash->SetGenerateOverlapEvents(false);
	Flash->SetRelativeScale3D(FVector::ZeroVector);
}

AMeshBurst* AMeshBurst::SpawnBurst(UWorld* World, TSubclassOf<AMeshBurst> Class, const FVector& Location, const FVector& Direction,
	float InSizeMultiplier, const FLinearColor* Color)
{
	if (!World || !Class)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMeshBurst* Burst = World->SpawnActor<AMeshBurst>(Class, FTransform(Location), Params);
	if (Burst)
	{
		Burst->SizeMultiplier = FMath::Max(0.05f, InSizeMultiplier);
		if (Color)
		{
			// 파티클 머티리얼(M_Character 계열)의 Color만 바꾼다. 다이내믹 인스턴스 하나라 조각 수와 상관없이 싸다.
			Burst->ParticleColor = *Color;
			if (UMaterialInstanceDynamic* MID = Burst->Particles->CreateDynamicMaterialInstance(0))
			{
				MID->SetVectorParameterValue(TEXT("Color"), *Color);
			}
		}
		Burst->Init(Location, Direction);
	}
	return Burst;
}

void AMeshBurst::Init(const FVector& Location, const FVector& Direction)
{
	Origin = Location;
	SetActorLocation(Location);
	FVector Dir = bFlatCone ? Direction.GetSafeNormal2D() : Direction.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		Dir = FVector::ForwardVector;
	}

	Particles->ClearInstances();
	AltParticles->ClearInstances();
	ParticleData.Reset();
	TArray<FTransform> Instances;
	TArray<FTransform> AltInstances;
	const bool bUseAlt = AltParticles->GetStaticMesh() != nullptr;
	const int32 Num = PresetSizes.Num() > 0 ? PresetSizes.Num() : Count;
	for (int32 i = 0; i < Num; ++i)
	{
		FVector Velocity;
		if (bFlatCone)
		{
			Velocity = Dir.RotateAngleAxis(FMath::FRandRange(-ConeAngle, ConeAngle), FVector::UpVector);
		}
		else
		{
			Velocity = FMath::VRandCone(Dir, FMath::DegreesToRadians(ConeAngle));
		}
		// 큰 효과(SizeMultiplier)는 조각도 크고 더 멀리 퍼진다
		Velocity = (Velocity + FVector(0.f, 0.f, UpBias * FMath::FRand())).GetSafeNormal() * FMath::FRandRange(SpeedMin, SpeedMax)
			* FMath::Sqrt(SizeMultiplier);

		FParticle Particle;
		const FVector2D Disc = FMath::RandPointInCircle(SpawnRadius * SizeMultiplier);
		Particle.Location = Location + FVector(Disc.X, Disc.Y, FMath::FRandRange(-SpawnHeight, SpawnHeight) * SizeMultiplier);
		if (SpawnAlongLength > 0.f || SpawnHalfWidth > 0.f)
		{
			const FVector Flat = Dir.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Dir.GetSafeNormal2D();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Flat);
			Particle.Location += Flat * FMath::FRandRange(-0.5f, 0.5f) * SpawnAlongLength + Side * FMath::FRandRange(-SpawnHalfWidth, SpawnHalfWidth);
		}
		Particle.Velocity = Velocity;
		Particle.Spin = FRotator(FMath::FRandRange(-720.f, 720.f), FMath::FRandRange(-720.f, 720.f), 0.f);
		Particle.SizeScale = (PresetSizes.Num() > 0 ? PresetSizes[i] : FMath::FRandRange(0.7f, 1.3f)) * SizeMultiplier;
		// 두 번째 색이 있으면 번갈아 나눈다
		Particle.bAlt = bUseAlt && (i % 2 == 1);
		TArray<FTransform>& Target = Particle.bAlt ? AltInstances : Instances;
		Particle.InstanceIndex = Target.Num();
		ParticleData.Add(Particle);
		Target.Add(FTransform(FRotator::ZeroRotator, Particle.Location, FVector(SizeStart * Particle.SizeScale / 100.f)));
	}
	Particles->AddInstances(Instances, false);
	AltParticles->AddInstances(AltInstances, false);

	Age = 0.f;
	Advance(0.f);
	SetLifeSpan(FMath::Max(Lifetime, FlashTime) + 0.05f);
}

int32 AMeshBurst::GetParticleCount() const
{
	return (Particles ? Particles->GetInstanceCount() : 0) + (AltParticles ? AltParticles->GetInstanceCount() : 0);
}

void AMeshBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void AMeshBurst::Advance(float DeltaSeconds)
{
	Age += DeltaSeconds;
	const float Life = FMath::Clamp(Age / Lifetime, 0.f, 1.f);
	const float DragFactor = FMath::Exp(-Drag * DeltaSeconds);
	const float Size = FMath::Lerp(SizeStart, SizeEnd, Life);

	for (int32 i = 0; i < ParticleData.Num(); ++i)
	{
		FParticle& P = ParticleData[i];
		P.Velocity *= DragFactor;
		P.Velocity.Z += Gravity * DeltaSeconds;
		P.Location += P.Velocity * DeltaSeconds;

		const float S = Size * P.SizeScale / 100.f;
		FRotator Rotation = P.Spin * Age;
		FVector Scale(S);
		if (bAlignToVelocity && !P.Velocity.IsNearlyZero())
		{
			Rotation = P.Velocity.Rotation();
			Scale.X *= Stretch;
		}
		UInstancedStaticMeshComponent* Target = P.bAlt ? AltParticles.Get() : Particles.Get();
		Target->UpdateInstanceTransform(P.InstanceIndex, FTransform(Rotation, P.Location, Scale), true, false, true);
	}
	Particles->MarkRenderStateDirty();
	if (AltParticles->GetInstanceCount() > 0)
	{
		AltParticles->MarkRenderStateDirty();
	}

	// 섬광: 0 → 최대 → 0 (사인 반 주기)
	const float FlashAlpha = FlashTime > 0.f ? FMath::Clamp(Age / FlashTime, 0.f, 1.f) : 1.f;
	const float FlashScale = FlashSize * SizeMultiplier / 100.f * FMath::Sin(PI * FlashAlpha);
	Flash->SetWorldLocation(Origin);
	Flash->SetWorldScale3D(FVector(FMath::Max(FlashScale, 0.f)));
	Flash->SetVisibility(FlashAlpha < 1.f && FlashScale > 0.001f);
}
