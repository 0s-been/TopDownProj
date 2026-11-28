#include "Character/PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Combat/HealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Curves/CurveFloat.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// 대시 RootMotionSource를 찾거나 지울 때 쓰는 이름
	const FName DashRootMotionName(TEXT("PlayerDash"));
}

APlayerCharacter::APlayerCharacter()
{
	// 회전은 AimAt에서 직접 정한다. 컨트롤러 회전이나 이동 방향 회전을 켜두면 조준 회전과 서로 덮어쓰게 된다.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// 탑다운 고정 카메라. 캐릭터가 회전해도 카메라는 돌지 않도록 절대 회전을 쓴다.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f));
	CameraBoom->TargetArmLength = 1400.f;
	// 위에서 내려다보는 카메라라서 벽에 막혀 당겨질 일이 없고, 당겨지면 오히려 화면이 튄다.
	CameraBoom->bDoCollisionTest = false;

	TopDownCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCamera->bUsePawnControlRotation = false;
}

bool APlayerCharacter::CanAct() const
{
	return HealthComponent && !HealthComponent->IsDead();
}

void APlayerCharacter::AimAt(const FVector& WorldTarget)
{
	if (!CanAct())
	{
		return;
	}

	const FVector ToTarget = (WorldTarget - GetActorLocation()).GetSafeNormal2D();
	if (ToTarget.IsNearlyZero())
	{
		// 커서가 캐릭터 바로 위에 있으면 방향이 정해지지 않으므로 현재 방향을 유지한다.
		return;
	}

	SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
}

void APlayerCharacter::Move(const FVector& WorldDirection, float Scale)
{
	if (!CanAct() || IsDashing())
	{
		// 대시 중에는 이동 입력을 넣지 않는다. 대시 방향이 입력 때문에 틀어지지 않게 하기 위해서다.
		return;
	}

	AddMovementInput(WorldDirection.GetSafeNormal2D(), Scale);
}

void APlayerCharacter::MeleeAttack()
{
	if (!CanAct() || !TryConsumeCooldown(MeleeReadyTime, MeleeCooldown))
	{
		return;
	}

	UWorld* World = GetWorld();
	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);

	// 1) 타원의 긴 반지름을 반경으로 하는 구 안의 Pawn을 모두 찾는다. (반타원은 이 구 안에 완전히 들어간다)
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerMelee), false, this);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FMath::Max(MeleeForwardRadius, MeleeSideRadius)), Params);

	// 액터 하나가 컴포넌트 여러 개로 겹칠 수 있으므로 중복을 없앤다.
	TSet<AActor*> HitActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == this || !IsDamageableTarget(Target) || HitActors.Contains(Target))
		{
			continue;
		}

		// 2) 대상 위치를 캐릭터 기준 좌표(앞 = X, 오른쪽 = Y)로 바꾼다.
		const FVector Offset = (Target->GetActorLocation() - Origin) * FVector(1.f, 1.f, 0.f);
		const float LocalX = FVector::DotProduct(Offset, Forward);
		const float LocalY = FVector::DotProduct(Offset, Right);

		// 3) 뒤쪽(X < 0)이면 반타원 밖이다.
		if (LocalX < 0.f)
		{
			continue;
		}

		// 4) 타원 방정식 (x/a)^2 + (y/b)^2 <= 1.
		//    대상의 중심점만 보면 몸이 범위에 걸쳐 있어도 빗나가므로, 두 반지름을 대상의 캡슐 반지름만큼 늘린다.
		//    (원래 원형 판정도 Overlap이 캡슐 크기를 포함했으므로 같은 기준이다)
		const float TargetRadius = Target->GetSimpleCollisionRadius();
		const float A = MeleeForwardRadius + TargetRadius;
		const float B = MeleeSideRadius + TargetRadius;
		if (FMath::Square(LocalX / A) + FMath::Square(LocalY / B) > 1.f)
		{
			continue;
		}

		const FVector ToTarget = Offset.GetSafeNormal2D();
		HitActors.Add(Target);

		const FHitResult Hit(Target, Overlap.GetComponent(), Target->GetActorLocation(), -ToTarget);
		UGameplayStatics::ApplyPointDamage(Target, MeleeDamage, ToTarget, Hit, GetController(), this, MeleeDamageType);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugAttacks)
	{
		// 판정 범위인 전방 반타원을 선분으로 그린다. (대상 캡슐만큼 늘린 범위가 아니라 설정한 반지름 그대로)
		auto EllipsePoint = [&](float AngleDeg)
		{
			const float Rad = FMath::DegreesToRadians(AngleDeg);
			return Origin + Forward * (MeleeForwardRadius * FMath::Cos(Rad)) + Right * (MeleeSideRadius * FMath::Sin(Rad));
		};
		constexpr int32 Segments = 24;
		FVector Prev = EllipsePoint(-90.f);
		for (int32 i = 1; i <= Segments; ++i)
		{
			const FVector Next = EllipsePoint(-90.f + 180.f * i / Segments);
			DrawDebugLine(World, Prev, Next, FColor::Yellow, false, 0.5f, 0, 2.f);
			Prev = Next;
		}
		DrawDebugLine(World, EllipsePoint(-90.f), EllipsePoint(90.f), FColor::Yellow, false, 0.5f, 0, 2.f);
	}
#endif

	ReceiveMeleeAttack(HitActors.Num());
}

void APlayerCharacter::FireShotgun()
{
	if (!CanAct() || !TryConsumeCooldown(ShotgunReadyTime, ShotgunCooldown))
	{
		return;
	}

	UWorld* World = GetWorld();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	// 캡슐 바깥에서 쏘기 시작한다. 캡슐 안에서 시작하면 다른 액터와 붙어 있을 때 판정이 어긋날 수 있다.
	const FVector Start = GetActorLocation() + Forward * GetCapsuleComponent()->GetScaledCapsuleRadius();

	// 벽(WorldStatic/WorldDynamic)에 막히고, Pawn에 맞는다.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerShotgun), false, this);

	TArray<FVector> PelletEnds;
	PelletEnds.Reserve(PelletCount);

	for (int32 i = 0; i < PelletCount; ++i)
	{
		// 부채꼴을 균등하게 나눈다. 한 발이면 정면으로 쏜다.
		const float Alpha = PelletCount > 1 ? static_cast<float>(i) / (PelletCount - 1) : 0.5f;
		const float Angle = FMath::Lerp(-ShotgunSpreadAngle * 0.5f, ShotgunSpreadAngle * 0.5f, Alpha);
		const FVector Direction = Forward.RotateAngleAxis(Angle, FVector::UpVector);
		const FVector End = Start + Direction * ShotgunRange;

		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, Params);
		PelletEnds.Add(bHit ? Hit.ImpactPoint : End);

		// 데미지는 발마다 준다. "적 하나당 연출 한 번"으로 묶는 것은 HitReactionComponent가 맡는다.
		if (bHit && IsDamageableTarget(Hit.GetActor()))
		{
			UGameplayStatics::ApplyPointDamage(Hit.GetActor(), PelletDamage, Direction, Hit, GetController(), this, ShotgunDamageType);
		}

#if ENABLE_DRAW_DEBUG
		if (bDrawDebugAttacks)
		{
			DrawDebugLine(World, Start, PelletEnds.Last(), bHit ? FColor::Red : FColor::Green, false, 0.5f, 0, 1.5f);
		}
#endif
	}

	ReceiveShotgunFired(PelletEnds);
}

void APlayerCharacter::Dash()
{
	if (!CanAct() || IsDashing() || !TryConsumeCooldown(DashReadyTime, DashCooldown))
	{
		return;
	}

	// 이동 입력 방향이 있으면 그쪽으로, 없으면 바라보는 방향으로 대시한다.
	FVector Direction = GetLastMovementInputVector().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = GetActorForwardVector().GetSafeNormal2D();
	}

	// RootMotionSource로 대시한다. LaunchCharacter를 쓰면 캐릭터가 Falling 상태가 되고
	// 착지 마찰이 생겨 거리가 들쭉날쭉해진다. RootMotionSource는 정해진 시간 동안 속도를 덮어쓰므로
	// 거리가 일정하고, 벽 충돌은 CharacterMovement가 평소처럼 처리한다.
	//
	// 속도 변화(급가속/급감속)는 엔진의 StrengthOverTime 곡선으로 만든다.
	// 엔진이 매 프레임 "최고 속도 x 곡선(진행도)"를 적용하므로, 이동 거리 = 최고 속도 x 시간 x 곡선 넓이다.
	// 그래서 최고 속도를 거리에서 거꾸로 계산하면, 곡선 모양을 바꿔도 거리는 DashDistance로 유지된다.
	UCurveFloat* Curve = GetDashCurve();
	const float CurveArea = ComputeCurveArea(Curve);
	const float PeakSpeed = CurveArea > UE_KINDA_SMALL_NUMBER ? DashDistance / (DashDuration * CurveArea) : 0.f;

	TSharedPtr<FRootMotionSource_ConstantForce> DashForce = MakeShared<FRootMotionSource_ConstantForce>();
	DashForce->InstanceName = DashRootMotionName;
	DashForce->AccumulateMode = ERootMotionAccumulateMode::Override;
	DashForce->Priority = 5;
	DashForce->Force = Direction * PeakSpeed;
	DashForce->Duration = DashDuration;
	DashForce->StrengthOverTime = Curve;
	// 곡선 끝에서 속도가 거의 0이 되지만, 혹시 남은 속도가 있으면 걷기 최고 속도로 잘라 미끄러지지 않게 한다.
	DashForce->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	DashForce->FinishVelocityParams.ClampVelocity = GetCharacterMovement()->MaxWalkSpeed;
	GetCharacterMovement()->ApplyRootMotionSource(DashForce);

	DashEndTime = GetWorld()->GetTimeSeconds() + DashDuration;

	ReceiveDash(Direction);
}

bool APlayerCharacter::IsDashing() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < DashEndTime;
}

void APlayerCharacter::HandleDeath(AController* Killer)
{
	// 대시 도중에 죽으면 RootMotionSource가 남아서 시체가 미끄러지므로 먼저 제거한다.
	GetCharacterMovement()->RemoveRootMotionSource(DashRootMotionName);
	DashEndTime = 0.0;

	Super::HandleDeath(Killer);
}

bool APlayerCharacter::IsDamageableTarget(const AActor* Target)
{
	if (!Target)
	{
		return false;
	}

	const UHealthComponent* Health = Target->FindComponentByClass<UHealthComponent>();
	return Health && !Health->IsDead();
}

UCurveFloat* APlayerCharacter::GetDashCurve()
{
	if (DashSpeedCurve)
	{
		return DashSpeedCurve;
	}

	if (!DefaultDashSpeedCurve)
	{
		// 기본 대시 곡선 (X = 진행도 0~1, Y = 최고 속도 대비 비율)
		//  0.00 → 0.60 : 0에서 시작하지 않는다. 누르는 순간 바로 튀어나가는 느낌(급가속)
		//  0.08 → 1.00 : 아주 짧은 시간에 최고 속도에 도달
		//  0.40 → 0.90 : 최고 속도 근처를 잠깐 유지 (거리의 대부분이 여기서 나온다)
		//  0.65 → 0.20 : 짧은 구간에 속도를 크게 잃는다(급감속). 브레이크를 밟는 느낌
		//  1.00 → 0.00 : 완전히 멈춘 뒤 일반 이동으로 돌아간다
		DefaultDashSpeedCurve = NewObject<UCurveFloat>(this, TEXT("DefaultDashSpeedCurve"), RF_Transient);
		FRichCurve& Rich = DefaultDashSpeedCurve->FloatCurve;
		const TPair<float, float> Keys[] = { {0.f, 0.6f}, {0.08f, 1.f}, {0.4f, 0.9f}, {0.65f, 0.2f}, {1.f, 0.f} };
		for (const TPair<float, float>& Key : Keys)
		{
			const FKeyHandle Handle = Rich.AddKey(Key.Key, Key.Value);
			Rich.SetKeyInterpMode(Handle, RCIM_Cubic, false);
			// SmartAuto는 키 사이에서 값이 키 값보다 넘치거나 모자라지 않게 탄젠트를 잡는다.
			// 일반 Auto는 곡선이 0 아래로 내려갈 수 있고, 그러면 힘이 반대로 걸려 대시 끝에 뒤로 밀린다.
			Rich.SetKeyTangentMode(Handle, RCTM_SmartAuto, false);
		}
		Rich.AutoSetTangents();
	}
	return DefaultDashSpeedCurve;
}

float APlayerCharacter::ComputeCurveArea(const UCurveFloat* Curve)
{
	if (!Curve)
	{
		return 1.f; // 곡선이 없으면 등속 대시와 같다
	}

	// 0~1 구간을 잘게 나눠 사다리꼴 적분한다. 대시할 때 한 번만 계산하므로 비용은 무시할 수준이다.
	constexpr int32 Steps = 200;
	float Area = 0.f;
	float Prev = FMath::Max(Curve->GetFloatValue(0.f), 0.f);
	for (int32 i = 1; i <= Steps; ++i)
	{
		const float Value = FMath::Max(Curve->GetFloatValue(static_cast<float>(i) / Steps), 0.f);
		Area += (Prev + Value) * 0.5f / Steps;
		Prev = Value;
	}
	return Area;
}

bool APlayerCharacter::TryConsumeCooldown(double& InOutReadyTime, float Cooldown) const
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < InOutReadyTime)
	{
		return false;
	}

	InOutReadyTime = Now + Cooldown;
	return true;
}
