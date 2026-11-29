#include "Combat/HitReactionComponent.h"

#include "Combat/HealthComponent.h"
#include "Combat/MeshBurst.h"
#include "Combat/TopDownDamageType.h"
#include "Components/MeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName HitFlashParam(TEXT("HitFlash"));
	const FName GlowParam(TEXT("Glow"));
}

UHitReactionComponent::UHitReactionComponent()
{
	// 플래시가 사라지는 동안만 Tick한다. 평소에는 꺼 둔다.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UHitReactionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>())
	{
		Health->OnDamaged.AddUniqueDynamic(this, &ThisClass::HandleDamaged);
	}
	CacheMaterials();

	// 휘청에 쓸 몸 메시와 원래 자세
	TArray<USceneComponent*> Components;
	GetOwner()->GetComponents<USceneComponent>(Components);
	for (USceneComponent* Component : Components)
	{
		if (Component->GetFName() == LeanComponentName)
		{
			LeanTarget = Component;
			LeanBaseRelative = Component->GetRelativeTransform();
			break;
		}
	}
}

float UHitReactionComponent::GetLeanAngleAt(float Age) const
{
	if (Age < 0.f || Age >= HitLeanDuration)
	{
		return 0.f;
	}
	// 빠르게 젖혀지고(0.06초, ease-out), 살짝 앞으로 되튕겼다가(코사인) 줄어들며 돌아온다
	constexpr float Rise = 0.06f;
	if (Age < Rise)
	{
		const float X = Age / Rise;
		return HitLeanAngle * (1.f - FMath::Square(1.f - X));
	}
	const float E = (Age - Rise) / FMath::Max(0.01f, HitLeanDuration - Rise);
	return HitLeanAngle * FMath::Square(1.f - E) * FMath::Cos(E * PI * 1.5f);
}

float UHitReactionComponent::GetCurrentLeanAngle() const
{
	const UWorld* World = GetWorld();
	return World ? GetLeanAngleAt(static_cast<float>(World->GetTimeSeconds() - LeanStartTime)) : 0.f;
}

void UHitReactionComponent::StartLean(const FVector& Direction)
{
	if (!LeanTarget.IsValid())
	{
		return;
	}
	LeanDirection = Direction;
	LeanStartTime = GetWorld()->GetTimeSeconds();
	SetComponentTickEnabled(true);
	ApplyLean();
}

void UHitReactionComponent::ApplyLean()
{
	USceneComponent* Target = LeanTarget.Get();
	if (!Target)
	{
		return;
	}
	const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - LeanStartTime);
	if (Age >= HitLeanDuration || LeanDirection.IsNearlyZero())
	{
		if (bLeanApplied)
		{
			Target->SetRelativeTransform(LeanBaseRelative);
			bLeanApplied = false;
		}
		return;
	}
	// 발(캡슐 바닥)을 축으로, 맞은 방향 쪽으로 윗몸이 넘어가게 돌린다.
	// 축 = Up x 방향: 이 축으로 +각도 돌리면 위쪽이 방향 쪽으로 기운다.
	AActor* Owner = GetOwner();
	const FTransform ParentTransform = Target->GetAttachParent() ? Target->GetAttachParent()->GetComponentTransform() : Owner->GetActorTransform();
	const FTransform BaseWorld = LeanBaseRelative * ParentTransform;
	const FVector Pivot = Owner->GetActorLocation() - FVector(0.f, 0.f, Owner->GetSimpleCollisionHalfHeight());
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, LeanDirection).GetSafeNormal();
	const FQuat Tilt(Axis, FMath::DegreesToRadians(GetLeanAngleAt(Age)));
	Target->SetWorldLocationAndRotation(Pivot + Tilt.RotateVector(BaseWorld.GetLocation() - Pivot), Tilt * BaseWorld.GetRotation());
	bLeanApplied = true;
}

void UHitReactionComponent::CacheMaterials()
{
	Materials.Reset();
	TArray<UMeshComponent*> Meshes;
	GetOwner()->GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		// WidgetComponent도 MeshComponent를 상속한다. 위젯 렌더링용 머티리얼은 엔진이 관리하므로 건드리지 않는다.
		if (Mesh->IsA<UWidgetComponent>())
		{
			continue;
		}
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(Index))
			{
				Materials.Add(MID);
			}
		}
	}
}

void UHitReactionComponent::SetScalarOnAll(FName Param, float Value)
{
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(Param, Value);
		}
	}
}

bool UHitReactionComponent::IsStaggered() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < StaggerUntil;
}

void UHitReactionComponent::SetGlow(float Value)
{
	SetScalarOnAll(GlowParam, Value);
}

void UHitReactionComponent::HandleDamaged(UHealthComponent* Health, const FDamageReceivedInfo& Info)
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();

	// 산탄 여러 발이 동시에 맞으면 연출은 한 번만 한다 (플래시, 쉐이크, 사운드, 넉백이 발 수만큼 겹치지 않게).
	if (LastReactionTime >= 0.0 && Now - LastReactionTime <= MergeWindow)
	{
		return;
	}
	LastReactionTime = Now;
	++ReactionCount;

	const UTopDownDamageType* DamageType = Info.DamageTypeClass && Info.DamageTypeClass->IsChildOf<UTopDownDamageType>()
		? GetDefault<UTopDownDamageType>(Info.DamageTypeClass) : nullptr;

	// 1) 히트 플래시
	FlashAlpha = 1.f;
	SetScalarOnAll(HitFlashParam, FlashAlpha);
	SetComponentTickEnabled(true);

	// 2) 약한 넉백: XY 평면으로만 짧게 민다
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (bApplyKnockback && DamageType && Character && DamageType->KnockbackStrength * KnockbackScale > 0.f && !Health->IsDead())
	{
		const FVector Direction = Info.ShotDirection.GetSafeNormal2D();
		if (!Direction.IsNearlyZero())
		{
			Character->LaunchCharacter(Direction * DamageType->KnockbackStrength * KnockbackScale, true, false);
		}
	}

	// 3) 경직
	if (bApplyStagger && DamageType && DamageType->StaggerDuration > 0.f)
	{
		StaggerUntil = FMath::Max(StaggerUntil, Now + DamageType->StaggerDuration * StaggerScale);
	}

	// 4) 카메라 쉐이크: 맞은 쪽이 플레이어면 맞은 플레이어 화면, 아니면 때린 플레이어 화면
	if (DamageType && DamageType->CameraShakeClass)
	{
		APlayerController* ShakeTarget = nullptr;
		if (const APawn* Pawn = Cast<APawn>(GetOwner()); Pawn && Pawn->IsPlayerControlled())
		{
			ShakeTarget = Cast<APlayerController>(Pawn->GetController());
		}
		else
		{
			ShakeTarget = Cast<APlayerController>(Info.InstigatedBy);
		}
		if (ShakeTarget)
		{
			ShakeTarget->ClientStartCameraShake(DamageType->CameraShakeClass, DamageType->CameraShakeScale);
		}
	}

	// 5) 피격 사운드
	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, GetOwner()->GetActorLocation());
	}

	// 6) 휘청 (적만): 맞은 방향으로 젖혀진다
	const FVector HitDirection = Info.ShotDirection.GetSafeNormal2D();
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!(OwnerPawn && OwnerPawn->IsPlayerControlled()) && !HitDirection.IsNearlyZero())
	{
		StartLean(HitDirection);
	}

	// 7) 피격 이펙트: 몸 표면 바로 바깥의 맞은 쪽(때린 쪽을 향한 면), 어깨 높이에서 때린 쪽으로 튄다.
	//    몸 안쪽이나 낮은 곳에서 터지면 몸 메시와 위에서 내려다보는 카메라 각도 때문에 가려진다.
	if (HitEffectClass)
	{
		const AActor* Owner = GetOwner();
		const FVector Toward = HitDirection.IsNearlyZero() ? Owner->GetActorForwardVector() : -HitDirection;
		const FVector At = Owner->GetActorLocation() + Toward * Owner->GetSimpleCollisionRadius() * 1.15f
			+ FVector(0.f, 0.f, Owner->GetSimpleCollisionHalfHeight() * 0.4f);
		AMeshBurst::SpawnBurst(World, HitEffectClass, At, Toward);
	}
}

void UHitReactionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	FlashAlpha = FMath::Max(0.f, FlashAlpha - DeltaTime / FlashDuration);
	SetScalarOnAll(HitFlashParam, FlashAlpha);
	ApplyLean();
	// 플래시와 휘청이 둘 다 끝나면 Tick을 끈다
	if (FlashAlpha <= 0.f && !bLeanApplied)
	{
		SetComponentTickEnabled(false);
	}
}
