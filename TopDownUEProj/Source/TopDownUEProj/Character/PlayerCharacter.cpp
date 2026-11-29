#include "Character/PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Combat/AreaIndicator.h"
#include "Combat/BladeTornado.h"
#include "Combat/ShellCasing.h"
#include "Character/UltimateComponent.h"
#include "Combat/HitReactionComponent.h"
#include "Combat/MeshBurst.h"
#include "Combat/ShotgunBlast.h"
#include "Components/AudioComponent.h"
#include "Combat/ShotgunPellet.h"
#include "Combat/TopDownCameraShake.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "UI/CooldownRingWidget.h"
#include "UI/ShotgunAmmoWidget.h"
#include "UI/SlashArcWidget.h"
#include "Combat/HealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Curves/CurveFloat.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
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
	// 베이스 클래스는 Tick을 끄지만(이벤트로만 동작), 플레이어는 무기 연출·반동·차징 완료 알림을 매 프레임 적용해야 하므로 켠다.
	// (처음에 이걸 빠뜨려서 무기가 움직이지 않고 샷건이 계속 보이던 버그가 있었다)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// 캐릭터는 WASD로 움직이는 방향을 본다(피드백: 커서 쪽으로 도는 것을 뺌). 이동 방향으로 빠르게 돈다.
	// 공격(콤보·차징·대시·샷건)은 바라보는 방향 = 마지막 이동 방향으로 나간다. 커서는 필살기 방향에만 쓴다.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 1440.f, 0.f);

	Ultimate = CreateDefaultSubobject<UUltimateComponent>(TEXT("Ultimate"));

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

	// 근접 쿨타임 링: 발밑(캡슐 바닥 바로 위)에 바닥과 나란히 눕힌다.
	// 위젯 면은 기본적으로 +X를 보므로 Pitch 90으로 위(+Z, 카메라 쪽)를 보게 한다.
	MeleeRing = CreateDefaultSubobject<UWidgetComponent>(TEXT("MeleeRing"));
	MeleeRing->SetupAttachment(RootComponent);
	MeleeRing->SetWidgetSpace(EWidgetSpace::World);
	MeleeRing->SetUsingAbsoluteRotation(true);
	MeleeRing->SetWorldRotation(FRotator(90.f, 0.f, 0.f));
	MeleeRing->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 2.f));
	// 월드 공간 위젯은 픽셀 1개가 1cm다. 지름 160cm 링
	MeleeRing->SetDrawSize(FVector2D(160.f, 160.f));
	MeleeRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeleeRing->SetCastShadow(false);
	// 바닥을 비추는 표시라 마우스 입력을 받을 필요가 없다.
	MeleeRing->SetGenerateOverlapEvents(false);

	// 베기 호: 캐릭터와 함께 회전하도록 상대 회전으로 눕힌다. 위젯 세로축이 캐릭터 앞쪽을 향한다.
	SlashArc = CreateDefaultSubobject<UWidgetComponent>(TEXT("SlashArc"));
	SlashArc->SetupAttachment(RootComponent);
	SlashArc->SetWidgetSpace(EWidgetSpace::World);
	// 회전은 월드 기준(절대 회전)으로 두고, 공격할 때마다 그 공격의 방향으로 맞춘다.
	// 캐릭터를 따라 돌게 하면 공격 직후 커서를 돌릴 때 호가 같이 돌아가서, 실제 판정(클릭한 순간의 방향)과 어긋난다.
	SlashArc->SetUsingAbsoluteRotation(true);
	SlashArc->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	SlashArc->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 3.f));
	SlashArc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SlashArc->SetCastShadow(false);
	SlashArc->SetGenerateOverlapEvents(false);

	// 무기 모델: 몸 기울기 축(발밑) 아래에 근접 무기 축과 샷건 축을 둔다. 모두 보여 주기용이라 충돌이 없다.
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	VisualPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualPivot"));
	VisualPivot->SetupAttachment(RootComponent);
	VisualPivot->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight));

	WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
	WeaponPivot->SetupAttachment(VisualPivot);
	WeaponPivot->SetRelativeLocation(FVector(0.f, 0.f, HalfHeight));
	// 무기 방향도 월드 기준으로 직접 정한다. 휘두르는 동안은 공격 방향에 고정되어 판정과 같은 곳을 벤다.
	WeaponPivot->SetUsingAbsoluteRotation(true);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(WeaponPivot);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetGenerateOverlapEvents(false);
	WeaponMesh->SetCanEverAffectNavigation(false);

	ShotgunPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ShotgunPivot"));
	ShotgunPivot->SetupAttachment(VisualPivot);
	ShotgunPivot->SetRelativeLocation(FVector(25.f, 18.f, HalfHeight + 15.f));

	ShotgunMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShotgunMesh"));
	ShotgunMesh->SetupAttachment(ShotgunPivot);
	ShotgunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShotgunMesh->SetGenerateOverlapEvents(false);
	ShotgunMesh->SetCanEverAffectNavigation(false);

	// 샷건 탄 표시: 화면 공간 위젯. Pivot X를 음수로 두면 붙은 지점의 오른쪽에 그려진다.
	ShotgunAmmoWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("ShotgunAmmoWidget"));
	ShotgunAmmoWidget->SetupAttachment(RootComponent);
	ShotgunAmmoWidget->SetWidgetSpace(EWidgetSpace::Screen);
	ShotgunAmmoWidget->SetDrawSize(FVector2D(66.f, 66.f));
	ShotgunAmmoWidget->SetPivot(FVector2D(-0.7f, 0.5f));
	ShotgunAmmoWidget->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
	ShotgunAmmoWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShotgunAmmoWidget->SetGenerateOverlapEvents(false);

	// 차징 알갱이: 캡슐 중심 기준 원형으로 배치하고 Tick에서 움직인다
	ChargeMotes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ChargeMotes"));
	ChargeMotes->SetupAttachment(RootComponent);
	ChargeMotes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ChargeMotes->SetGenerateOverlapEvents(false);
	ChargeMotes->SetCastShadow(false);
	ChargeMotes->SetCanEverAffectNavigation(false);
	// 캐릭터가 돌아도 알갱이 배치가 같이 휘둘리지 않게 월드 회전 고정
	ChargeMotes->SetUsingAbsoluteRotation(true);

	// 검 궤적: 점 위치를 월드 좌표로 넣는다 (캐릭터가 움직여도 궤적은 지나간 자리에 남는다)
	SwordTrail = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SwordTrail"));
	SwordTrail->SetupAttachment(RootComponent);
	SwordTrail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SwordTrail->SetGenerateOverlapEvents(false);
	SwordTrail->SetCastShadow(false);
	SwordTrail->SetCanEverAffectNavigation(false);
	SwordTrail->SetUsingAbsoluteLocation(true);
	SwordTrail->SetUsingAbsoluteRotation(true);
	SwordTrail->SetUsingAbsoluteScale(true);
	SwordTrail->SetWorldLocation(FVector::ZeroVector);
}

void APlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 링 위젯에 쿨타임을 물어볼 대상을 알려 준다. (위젯은 컴포넌트 BeginPlay에서 이미 만들어져 있다)
	if (UCooldownRingWidget* Ring = Cast<UCooldownRingWidget>(MeleeRing->GetUserWidgetObject()))
	{
		Ring->SetPlayer(this);
	}

	// 베기 호 크기를 근접 판정 반타원에 맞춘다 (월드 위젯은 1픽셀 = 1cm).
	// 가로 = 좌우 지름, 세로 = 앞뒤 지름. 호는 앞쪽 절반만 그리므로 판정 범위와 같은 모양이 된다.
	SlashArc->SetDrawSize(FVector2D(MeleeSideRadius * 2.f, MeleeForwardRadius * 2.f));

	// BP에서 붙인 몸 메시(캡슐 바로 아래)를 몸 기울기 축 아래로 옮긴다. 월드 위치는 그대로 둔다.
	// BP 컴포넌트 구조를 바꾸지 않고, 반동 때 몸과 무기가 함께 젖혀지게 하기 위해서다.
	TArray<USceneComponent*> RootChildren;
	GetRootComponent()->GetChildrenComponents(false, RootChildren);
	for (USceneComponent* Child : RootChildren)
	{
		if (Child && Child->IsA<UStaticMeshComponent>())
		{
			Child->AttachToComponent(VisualPivot, FAttachmentTransformRules::KeepWorldTransform);
		}
	}

	ShotgunPivot->SetVisibility(false, true);
	ShotgunAmmo = ShotgunMagazine;
	if (UShotgunAmmoWidget* Ammo = Cast<UShotgunAmmoWidget>(ShotgunAmmoWidget->GetUserWidgetObject()))
	{
		Ammo->SetPlayer(this);
	}
	BaseArmLength = CameraBoom->TargetArmLength;
	ChargeMotes->ClearInstances();
	for (int32 i = 0; i < ChargeMoteCount; ++i)
	{
		ChargeMotes->AddInstance(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(ChargeMoteSize / 100.f)), false);
	}
	ChargeMotes->SetVisibility(false);
	bShotgunShownApplied = false;

	// 칼끝 거리: 지정하지 않았으면 검 메시의 앞쪽 끝(+X)에서 계산한다 (검은 +X 방향으로 뻗어 있다)
	if (SwordTipDistance <= 0.f && WeaponMesh->GetStaticMesh())
	{
		const FBox Box = WeaponMesh->GetStaticMesh()->GetBoundingBox();
		SwordTipDistance = WeaponMesh->GetRelativeLocation().X + Box.Max.X * WeaponMesh->GetRelativeScale3D().X;
	}
	SwordTipDistance = FMath::Max(SwordTipDistance, 50.f);
	WeaponPivotBaseLocation = WeaponPivot->GetRelativeLocation();
	SwordTrail->SetWorldLocation(FVector::ZeroVector);
	ApplyVisualPose();
}

// ---- 무기 모델 연출 ----

double APlayerCharacter::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

void APlayerCharacter::StartWeaponSwing(float FromYaw, float ToYaw, float Duration)
{
	SwingFromYaw = FromYaw;
	SwingToYaw = ToYaw;
	SwingDuration = FMath::Max(0.01f, Duration);
	SwingStartTime = GetNow();
	// 이 공격의 방향(판정에 쓴 방향)을 기억한다. 휘두르는 동안은 커서를 돌려도 이 방향 기준으로 벤다.
	SwingBaseYaw = GetActorRotation().Yaw;
	// 끌던 검은 바로 들어 올린다 (휘두르는 궤적이 판정과 같은 높이·방향이 되게)
	SwordDragAlpha = 0.f;
}

namespace
{
	// 차징 내려찍기 동작 시간: 찍는 시간, 바닥에 박힌 채 멈추는 시간, 돌아오는 시간
	constexpr float SlamDownTime = 0.08f;
	constexpr float SlamHoldTime = 0.3f;
	constexpr float SlamReturnTime = 0.22f;
	// 차징을 시작하고 검을 머리 위로 다 들 때까지의 시간
	constexpr float ChargeRaiseTime = 0.2f;
}

float APlayerCharacter::GetWeaponPitch() const
{
	// 필살기 연출 중에는 검 자세를 필살기가 정한다 (옥스 자세, 찌르기)
	if (Ultimate && Ultimate->OverridesWeaponPose())
	{
		return Ultimate->GetWeaponPitch();
	}
	const float SlamT = static_cast<float>(GetNow() - ChargedSlamTime);
	if (SlamT >= 0.f && SlamT < SlamDownTime + SlamHoldTime + SlamReturnTime)
	{
		if (SlamT < SlamDownTime)
		{
			// 머리 위에서 바닥으로 빠르게 내려찍는다 (갈수록 빨라짐)
			return FMath::Lerp(ChargeRaisePitch, ChargeSlamPitch, FMath::Square(SlamT / SlamDownTime));
		}
		if (SlamT < SlamDownTime + SlamHoldTime)
		{
			return ChargeSlamPitch;
		}
		return FMath::Lerp(ChargeSlamPitch, 0.f, FMath::SmoothStep(0.f, 1.f, (SlamT - SlamDownTime - SlamHoldTime) / SlamReturnTime));
	}
	if (IsChargingMelee())
	{
		// 차징이 보이기 시작하면 검을 머리 위로 들어 올린다
		const float Held = static_cast<float>(GetNow() - MeleePressTime) - ChargeVisibleDelay;
		return ChargeRaisePitch * FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Held / ChargeRaiseTime, 0.f, 1.f));
	}
	// 평소: 달리는 동안은 칼끝이 바닥에 닿게 내린다
	return GetSwordDragPitch() * SwordDragAlpha;
}

float APlayerCharacter::GetSwordDragPitch() const
{
	// 검 축 높이(발에서 WeaponPivot까지)와 칼끝 거리로, 칼끝이 바닥에 닿는 각도를 구한다
	const float Height = WeaponPivot->GetRelativeLocation().Z;
	const float Ratio = FMath::Clamp(Height / FMath::Max(SwordTipDistance, 1.f), 0.f, 0.95f);
	return -FMath::RadiansToDegrees(FMath::Asin(Ratio));
}

bool APlayerCharacter::IsWeaponIdle() const
{
	// 휘두르기·멈춤·복귀가 다 끝났고, 차징·내려찍기·샷건 중이 아님
	const double Now = GetNow();
	return Now - SwingStartTime >= SwingDuration + WeaponHoldTime + WeaponReturnTime
		&& !IsChargingMelee()
		&& Now - ChargedSlamTime >= SlamDownTime + SlamHoldTime + SlamReturnTime
		&& !IsShotgunModelShown();
}

FVector APlayerCharacter::GetSwordTipLocation() const
{
	return WeaponPivot->GetComponentLocation() + WeaponPivot->GetForwardVector() * SwordTipDistance;
}

FVector APlayerCharacter::GetWeaponPivotLocation() const
{
	return WeaponPivot->GetComponentLocation();
}

float APlayerCharacter::GetWeaponWorldYaw() const
{
	if (Ultimate && Ultimate->OverridesWeaponPose())
	{
		return Ultimate->GetWeaponWorldYaw();
	}
	const float ActorYaw = GetActorRotation().Yaw;
	// 차징 중에는 검을 정면으로 들고, 내려찍는 동안은 찍은 방향에 고정한다
	if (IsChargingMelee())
	{
		return ActorYaw;
	}
	if (GetNow() - ChargedSlamTime < SlamDownTime + SlamHoldTime + SlamReturnTime)
	{
		return SwingBaseYaw;
	}
	const float T = static_cast<float>(GetNow() - SwingStartTime);
	if (T < SwingDuration)
	{
		// 빠르게 나갔다가 끝에서 느려지는 휘두르기 (ease-out). 공격 방향 기준으로 고정.
		const float Alpha = 1.f - FMath::Square(1.f - T / SwingDuration);
		return SwingBaseYaw + FMath::Lerp(SwingFromYaw, SwingToYaw, Alpha);
	}
	if (T < SwingDuration + WeaponHoldTime)
	{
		return SwingBaseYaw + SwingToYaw;
	}
	// 휘두른 끝(공격 방향 기준)에서 지금 바라보는 방향의 평소 자세로 돌아온다.
	// 회전 베기처럼 한 바퀴 돈 경우도 가까운 쪽으로 돌도록 각도 차를 -180~180으로 줄인다.
	const float Back = FMath::Clamp((T - SwingDuration - WeaponHoldTime) / WeaponReturnTime, 0.f, 1.f);
	const float From = SwingBaseYaw + SwingToYaw;
	const float Target = ActorYaw + WeaponIdleYaw;
	const float Idle = From + FRotator::NormalizeAxis(Target - From) * FMath::SmoothStep(0.f, 1.f, Back);
	// 달리는 동안은 이동 방향 뒤쪽으로 검을 끈다 (SwordDragAlpha만큼 섞음)
	return Idle + FRotator::NormalizeAxis(DragMoveYaw + SwordDragYawOffset - Idle) * SwordDragAlpha;
}

float APlayerCharacter::GetWeaponYaw() const
{
	return FRotator::NormalizeAxis(GetWeaponWorldYaw() - GetActorRotation().Yaw);
}

float APlayerCharacter::GetRecoilAlpha() const
{
	const float T = static_cast<float>(GetNow() - ShotgunFireTime);
	if (T < 0.f || T > RecoilKickTime + RecoilRecoverTime)
	{
		return 0.f;
	}
	if (T < RecoilKickTime)
	{
		// 쏘는 순간 확 젖혀진다
		return 1.f - FMath::Square(1.f - T / RecoilKickTime);
	}
	// 천천히 제자리로
	return 1.f - FMath::SmoothStep(0.f, 1.f, (T - RecoilKickTime) / RecoilRecoverTime);
}

bool APlayerCharacter::IsShotgunModelShown() const
{
	const double T = GetNow() - ShotgunFireTime;
	return T >= 0.0 && T < ShotgunShowTime;
}

void APlayerCharacter::ApplyVisualPose()
{
	const float Recoil = GetRecoilAlpha();
	// 몸은 뒤로(Pitch +), 샷건은 몸 기울기에 더해 총구가 RecoilMuzzlePitch까지 들린다.
	// 달리기 기울기: 발을 축으로 이동 방향(캐릭터 기준 RunLean)으로 윗몸을 기울인다. 축 = Up x 방향.
	FQuat Lean = FQuat::Identity;
	const float LeanDegrees = RunLean.Size();
	if (LeanDegrees > KINDA_SMALL_NUMBER)
	{
		const FVector LeanDir(RunLean.X / LeanDegrees, RunLean.Y / LeanDegrees, 0.f);
		Lean = FQuat(FVector::CrossProduct(FVector::UpVector, LeanDir), FMath::DegreesToRadians(LeanDegrees));
	}
	VisualPivot->SetRelativeRotation(Lean * FRotator(RecoilBodyPitch * Recoil, 0.f, 0.f).Quaternion());
	ShotgunPivot->SetRelativeRotation(FRotator((RecoilMuzzlePitch - RecoilBodyPitch) * Recoil, 0.f, 0.f));
	WeaponPivot->SetWorldRotation(FRotator(GetWeaponPitch(), GetWeaponWorldYaw(), 0.f));
	// 필살기: 옥스 자세(손잡이를 머리 옆으로)와 찌르며 내지르기는 검 축 위치도 옮긴다
	WeaponPivot->SetRelativeLocation(WeaponPivotBaseLocation + (Ultimate ? Ultimate->GetWeaponOffset() : FVector::ZeroVector));

	const bool bShotgun = IsShotgunModelShown();
	if (bShotgun != bShotgunShownApplied)
	{
		// 샷건을 쏘는 동안은 근접 무기를 숨기고 샷건만 보인다
		bShotgunShownApplied = bShotgun;
		ShotgunPivot->SetVisibility(bShotgun, true);
		WeaponPivot->SetVisibility(!bShotgun, true);
	}
}

float APlayerCharacter::GetSkillCooldownDuration(EPlayerSkill Skill) const
{
	switch (Skill)
	{
	// 콤보 3타·차징 공격은 쿨타임이 더 길다. 링이 실제 남은 비율을 보여 주도록 마지막에 쓴 값을 돌려준다.
	case EPlayerSkill::Melee:   return CurrentMeleeCooldown;
	// 샷건: 탄이 남아 있으면 연속 사격 간격, 비었으면 재장전 시간
	case EPlayerSkill::Shotgun: return GetShotgunAmmo() > 0 ? ShotgunShotInterval : ShotgunCooldown;
	case EPlayerSkill::Dash:    return DashCooldown;
	}
	return 0.f;
}

float APlayerCharacter::GetSkillCooldownRemaining(EPlayerSkill Skill) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}

	double ReadyTime = 0.0;
	switch (Skill)
	{
	case EPlayerSkill::Melee:   ReadyTime = MeleeReadyTime; break;
	case EPlayerSkill::Shotgun: ReadyTime = GetShotgunAmmo() > 0 ? ShotgunNextShotTime : ShotgunReadyTime; break;
	case EPlayerSkill::Dash:    ReadyTime = DashReadyTime; break;
	}
	return FMath::Max(0.f, static_cast<float>(ReadyTime - World->GetTimeSeconds()));
}

float APlayerCharacter::GetSkillCooldownRatio(EPlayerSkill Skill) const
{
	const float Duration = GetSkillCooldownDuration(Skill);
	return Duration > 0.f ? FMath::Clamp(GetSkillCooldownRemaining(Skill) / Duration, 0.f, 1.f) : 0.f;
}

bool APlayerCharacter::CanAct() const
{
	// 경직 중에는 행동하지 못한다. 플레이어는 BP에서 경직을 꺼 두었으므로(HANDOFF: 플레이 테스트 후 결정) 지금은 영향이 없다.
	// 필살기 연출 중(기 모으기 ~ 풍압 직후)에도 다른 행동을 하지 않는다
	return HealthComponent && !HealthComponent->IsDead() && !(HitReaction && HitReaction->IsStaggered())
		&& !(Ultimate && Ultimate->LocksActions());
}

void APlayerCharacter::FaceCursorForAttack()
{
	// 커서가 있으면(게임) 그쪽으로 즉시 돈다. 커서가 없으면(테스트 등) 지금 방향 그대로 쓴다.
	if (bHasCursorTarget)
	{
		const FVector ToCursor = (CursorTarget - GetActorLocation()).GetSafeNormal2D();
		if (!ToCursor.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.f, ToCursor.Rotation().Yaw, 0.f));
		}
	}
	AttackFacingUntil = GetNow() + AttackFacingHoldTime;
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void APlayerCharacter::UpdateFacingMode()
{
	// 차징 중에는 커서를 계속 바라본다(떼는 순간 그 방향으로 나간다). 공격 직후 잠깐은 공격 방향을 유지한다.
	// 그 밖에는 이동 방향을 본다.
	const bool bCharging = IsChargingMelee() && CanAct();
	if (bCharging && bHasCursorTarget)
	{
		const FVector ToCursor = (CursorTarget - GetActorLocation()).GetSafeNormal2D();
		if (!ToCursor.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.f, ToCursor.Rotation().Yaw, 0.f));
		}
	}
	const bool bHoldFacing = bCharging || GetNow() < AttackFacingUntil || (Ultimate && Ultimate->IsActive());
	GetCharacterMovement()->bOrientRotationToMovement = !bHoldFacing;
}

bool APlayerCharacter::UseUltimate()
{
	if (!CanAct() || IsDashing() || !Ultimate || !Ultimate->IsReady())
	{
		return false;
	}
	// 커서가 없으면(테스트 등) 바라보는 방향으로
	const FVector Aim = bHasCursorTarget ? CursorTarget : GetActorLocation() + GetActorForwardVector() * 1000.f;
	ResetMeleeCharge();
	return Ultimate->TryActivate(Aim);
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

	// 차징 중에는 느리게 걷는다. 강공격을 들고 자유롭게 뛰어다니지 못하게 하는 대가다.
	const float ChargeScale = IsChargingMelee() ? ChargeMoveSpeedScale : 1.f;
	AddMovementInput(WorldDirection.GetSafeNormal2D(), Scale * ChargeScale);
}

// ---- 좌클릭 입력: 누름/뗌 ----

void APlayerCharacter::MeleePressed()
{
	// 대시 중이면 기다리지 않고 바로 대시 경로를 벤다. 대시는 짧아서(0.25초) 떼기를 기다리면 놓친다.
	if (IsDashing())
	{
		DashSlash();
		return;
	}
	if (!CanAct())
	{
		return;
	}
	MeleePressTime = GetWorld()->GetTimeSeconds();
	bChargeFullNotified = false;
}

void APlayerCharacter::MeleeReleased()
{
	if (MeleePressTime < 0.0)
	{
		return;
	}
	const bool bFull = GetMeleeChargeRatio() >= 1.f;
	ResetMeleeCharge();
	if (bFull)
	{
		ChargedAttack();
	}
	else
	{
		MeleeAttack();
	}
}

void APlayerCharacter::ResetMeleeCharge()
{
	MeleePressTime = -1.0;
	bChargeFullNotified = false;
	if (HitReaction)
	{
		HitReaction->SetGlow(0.f);
	}
}

bool APlayerCharacter::IsChargingMelee() const
{
	const UWorld* World = GetWorld();
	return World && MeleePressTime >= 0.0 && World->GetTimeSeconds() - MeleePressTime >= ChargeVisibleDelay;
}

float APlayerCharacter::GetMeleeChargeRatio() const
{
	const UWorld* World = GetWorld();
	if (!World || MeleePressTime < 0.0)
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>(World->GetTimeSeconds() - MeleePressTime) / ChargeTime, 0.f, 1.f);
}

void APlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateFacingMode();
	UpdateRunPose(DeltaSeconds);
	ApplyVisualPose();
	UpdateSwordTrail();
	UpdateDragSparks();
	UpdateChargedWaves();
	UpdateChargeVisuals(DeltaSeconds);
	UpdateChargeHum();
	UpdateDashTrail();
	UpdateShotgunBurnSound();
	UpdateDashSlashTicks();
	// 대시가 끝나면 적과 다시 부딪힌다
	if (bDashPassThrough && !IsDashing())
	{
		bDashPassThrough = false;
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}

	// 차징이 다 찬 순간을 알린다: 소리 + 몸 발광. "지금 떼면 강공격"을 보고 들을 수 있게.
	if (MeleePressTime >= 0.0 && !bChargeFullNotified && GetMeleeChargeRatio() >= 1.f)
	{
		bChargeFullNotified = true;
		if (HitReaction)
		{
			HitReaction->SetGlow(ChargeFullGlow);
		}
		PlayAttackSound(ChargeReadySound);
	}
}

void APlayerCharacter::UpdateRunPose(float DeltaSeconds)
{
	// 이동 속도 비율과 방향(캐릭터 기준)으로 몸 기울기 목표를 정하고 부드럽게 따라간다
	const FVector Velocity = GetVelocity() * FVector(1.f, 1.f, 0.f);
	const float MaxSpeed = FMath::Max(1.f, GetCharacterMovement()->MaxWalkSpeed);
	RunSpeedRatio = HealthComponent->IsDead() ? 0.f : FMath::Clamp(Velocity.Size() / MaxSpeed, 0.f, 1.f);
	const FVector LocalDir = GetActorTransform().InverseTransformVectorNoScale(Velocity).GetSafeNormal2D();
	const FVector2D Target = FVector2D(LocalDir.X, LocalDir.Y) * (RunLeanAngle * RunSpeedRatio);
	RunLean = FMath::Vector2DInterpTo(RunLean, Target, DeltaSeconds, RunLeanInterpSpeed);

	// 검 끌기: 무기가 쉬는 중이고 충분히 빠르게 움직일 때
	if (RunSpeedRatio > 0.05f)
	{
		DragMoveYaw = Velocity.Rotation().Yaw;
	}
	const bool bWantDrag = IsWeaponIdle() && RunSpeedRatio > 0.35f;
	SwordDragAlpha = FMath::FInterpTo(SwordDragAlpha, bWantDrag ? 1.f : 0.f, DeltaSeconds, 8.f);
}

void APlayerCharacter::UpdateDragSparks()
{
	// 칼끝이 바닥에 닿아 있는 동안 일정 간격으로 불똥을 튀긴다 (진행 반대쪽 위로)
	if (!DragSparkClass || SwordDragAlpha < 0.8f || RunSpeedRatio < 0.35f)
	{
		return;
	}
	const double Now = GetNow();
	if (Now < NextDragSparkTime)
	{
		return;
	}
	NextDragSparkTime = Now + DragSparkInterval;
	FVector Tip = GetSwordTipLocation();
	Tip.Z = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f;
	const FVector Back = -FRotator(0.f, DragMoveYaw, 0.f).Vector();
	AMeshBurst::SpawnBurst(GetWorld(), DragSparkClass, Tip, (Back + FVector(0.f, 0.f, 0.6f)).GetSafeNormal());
}

void APlayerCharacter::UpdateSwordTrail()
{
	const double Now = GetNow();
	const int32 Before = TrailPoints.Num();
	TrailPoints.RemoveAll([&](const FTrailPoint& Point) { return Now - Point.BirthTime > SwordTrailLifetime; });

	// 궤적은 휘두르는 동안(콤보·회전)과 내려찍는 순간에만 남긴다
	const float SlamT = static_cast<float>(Now - ChargedSlamTime);
	const bool bActive = WeaponPivot->IsVisible()
		&& ((Now - SwingStartTime < SwingDuration && SwingFromYaw != SwingToYaw) || (SlamT >= 0.f && SlamT < SlamDownTime + 0.02f));
	const FRotator Rotation = WeaponPivot->GetComponentRotation();
	const FVector Pivot = WeaponPivot->GetComponentLocation();
	if (bActive)
	{
		if (!bTrailHasPrev)
		{
			PrevTrailRotation = Rotation;
			PrevTrailPivot = Pivot;
			PrevTrailTime = Now;
			bTrailHasPrev = true;
		}
		// 지난 프레임 자세에서 지금 자세까지 3도 간격으로 칼끝 점을 채워 넣어, 빠르게 휘둘러도 궤적이 끊기지 않게 한다.
		// 같은 프레임 안의 점들도 지나간 순서대로 조금씩 먼저 태어난 것으로 쳐서, 크기가 매끄럽게 이어진다.
		const float DeltaYaw = FRotator::NormalizeAxis(Rotation.Yaw - PrevTrailRotation.Yaw);
		const float DeltaPitch = Rotation.Pitch - PrevTrailRotation.Pitch;
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(FMath::Max(FMath::Abs(DeltaYaw), FMath::Abs(DeltaPitch)) / 3.f), 1, 60);
		const double FrameDelta = FMath::Max(0.0, Now - PrevTrailTime);
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const float A = static_cast<float>(Step) / Steps;
			const FVector Dir = FRotator(PrevTrailRotation.Pitch + DeltaPitch * A, PrevTrailRotation.Yaw + DeltaYaw * A, 0.f).Vector();
			const FVector Base = FMath::Lerp(PrevTrailPivot, Pivot, A);
			// 큐브는 칼날 길이 x 비율 크기로, 칼끝에서 손잡이 쪽으로 자기 크기만큼 걸쳐 놓는다 (칼날 바깥쪽을 덮는 띠)
			const float Size = SwordTipDistance * SwordTrailSizeRatio;
			TrailPoints.Add({ Base + Dir * (SwordTipDistance - Size * 0.5f), Now - FrameDelta * (1.0 - A), Size });
		}
		PrevTrailRotation = Rotation;
		PrevTrailPivot = Pivot;
		PrevTrailTime = Now;
	}
	else
	{
		bTrailHasPrev = false;
	}

	if (TrailPoints.Num() == 0 && Before == 0)
	{
		return;
	}
	// 점마다 나이에 따라 줄어드는 큐브로 다시 그린다
	TArray<FTransform> Instances;
	Instances.Reserve(TrailPoints.Num());
	for (const FTrailPoint& Point : TrailPoints)
	{
		const float Life = FMath::Clamp(static_cast<float>(Now - Point.BirthTime) / SwordTrailLifetime, 0.f, 1.f);
		// 빠르게 작아진다: (1 - 수명비율)^ShrinkPower
		Instances.Add(FTransform(FRotator::ZeroRotator, Point.Location, FVector(Point.Size * FMath::Pow(1.f - Life, SwordTrailShrinkPower) / 100.f)));
	}
	SwordTrail->ClearInstances();
	SwordTrail->AddInstances(Instances, false);
}

void APlayerCharacter::UpdateChargeHum()
{
	// 차징 중(짧은 클릭과 구분되는 시점부터)에만 낮은 "우우웅"을 반복 재생한다. 찰수록 음이 조금 올라가 "모이는" 느낌을 준다.
	const bool bWant = IsChargingMelee() && !HealthComponent->IsDead();
	if (bWant && !bChargeHumActive)
	{
		bChargeHumActive = true;
		if (ChargeLoopSound)
		{
			ChargeHumAudio = UGameplayStatics::SpawnSoundAttached(ChargeLoopSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, true);
			if (ChargeHumAudio)
			{
				ChargeHumAudio->FadeIn(0.15f);
			}
		}
	}
	else if (!bWant && bChargeHumActive)
	{
		bChargeHumActive = false;
		if (ChargeHumAudio)
		{
			ChargeHumAudio->FadeOut(0.12f, 0.f);
			ChargeHumAudio = nullptr;
		}
	}
	if (bChargeHumActive && ChargeHumAudio)
	{
		ChargeHumAudio->SetPitchMultiplier(FMath::Lerp(ChargeLoopPitchStart, ChargeLoopPitchFull, GetMeleeChargeRatio()));
	}
}

void APlayerCharacter::UpdateDashTrail()
{
	// 대시하는 동안 일정 간격으로 몸 뒤에 바람 줄기를 남긴다
	if (!IsDashing() || !DashTrailClass)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextDashTrailTime)
	{
		NextDashTrailTime = Now + DashTrailInterval;
		AMeshBurst::SpawnBurst(GetWorld(), DashTrailClass, GetActorLocation(), -DashDirection);
	}
}

float APlayerCharacter::GetComboWindowRatio() const
{
	if (GetComboIndex() == 0)
	{
		return 0.f;
	}
	return FMath::Clamp(1.f - static_cast<float>(GetNow() - LastComboTime) / ComboResetTime, 0.f, 1.f);
}

int32 APlayerCharacter::GetComboIndex() const
{
	const UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() - LastComboTime > ComboResetTime)
	{
		return 0;
	}
	return ComboIndex;
}

// ---- 공격 ----

void APlayerCharacter::MeleeAttack()
{
	if (!CanAct() || GetWorld()->GetTimeSeconds() < MeleeReadyTime)
	{
		return;
	}
	FaceCursorForAttack();

	const int32 Step = GetComboIndex();
	const FVector2D EllipseSize(MeleeSideRadius * 2.f, MeleeForwardRadius * 2.f);
	int32 HitCount = 0;

	switch (Step)
	{
	case 0:
	case 1:
		// 1·2타: 같은 반타원, 베는 방향만 반대 (1타는 한쪽 옆 → 앞 → 반대 옆, 2타는 그 반대로)
		HitCount = ApplyEllipseDamage(MeleeForwardRadius, MeleeSideRadius, MeleeDamage, MeleeDamageType);
		PlaySlashArc(EllipseSize, 0.25f, 0.5f, /*bReverse=*/ Step == 1, USlashArcWidget::SweepTime, ComboArcColor);
		// 무기도 베기 호와 같은 방향으로 휘두른다. 호는 오른쪽(+90) → 정면 → 왼쪽(-90), 2타는 반대.
		StartWeaponSwing(Step == 0 ? 90.f : -90.f, Step == 0 ? -90.f : 90.f, USlashArcWidget::SweepTime);
		PlayAttackSound(MeleeSound);
		CurrentMeleeCooldown = MeleeCooldown;
		LastMeleeAttack = Step == 0 ? EMeleeAttackKind::Combo1 : EMeleeAttackKind::Combo2;
		break;
	default:
		// 3타: 몸 주변을 한 바퀴 도는 회전 베기. 원 전체라 뒤에 붙은 적도 맞는다.
		HitCount = ApplyCircleDamage(SpinRadius, MeleeDamage * SpinDamageMultiplier, MeleeDamageType);
		PlaySlashArc(FVector2D(SpinRadius * 2.f, SpinRadius * 2.f), 0.f, 1.f, false, 0.18f, SpinArcColor);
		// 호는 뒤(180)에서 시작해 오른쪽 → 정면 → 왼쪽 → 뒤(-180)로 한 바퀴. 무기도 같이 한 바퀴 돈다.
		StartWeaponSwing(180.f, -180.f, 0.18f);
		PlayAttackSound(SpinSound ? SpinSound.Get() : MeleeSound.Get());
		// 한 바퀴 돈 뒤 그 자리에 칼날 용오름: 1.5배 원 안에 회전 베기와 같은 데미지를 0.5초 동안 5틱으로
		if (BladeTornadoClass)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			SpawnParams.Instigator = this;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ABladeTornado* Tornado = GetWorld()->SpawnActor<ABladeTornado>(BladeTornadoClass, FTransform(GetActorLocation()), SpawnParams))
			{
				const float FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				Tornado->Init(this, GetController(), GetActorLocation(), FeetZ, SpinRadius * TornadoRadiusScale,
					MeleeDamage * SpinDamageMultiplier * TornadoDamageScale);
				LastBladeTornado = Tornado;
			}
		}
		CurrentMeleeCooldown = FinisherCooldown;
		LastMeleeAttack = EMeleeAttackKind::Spin;
		break;
	}

	MeleeReadyTime = GetWorld()->GetTimeSeconds() + CurrentMeleeCooldown;
	LastComboTime = GetWorld()->GetTimeSeconds();
	ComboIndex = (Step + 1) % 3;

	ReceiveMeleeAttack(HitCount);
}

void APlayerCharacter::ChargedAttack()
{
	if (!CanAct() || GetWorld()->GetTimeSeconds() < MeleeReadyTime)
	{
		return;
	}
	FaceCursorForAttack();

	// 떼는 순간의 위치와 방향에 파도를 고정한다. 그 뒤 움직이거나 조준을 돌려도 파도는 처음 방향으로 퍼진다.
	ChargedOrigin = GetActorLocation();
	ChargedForward = GetActorForwardVector().GetSafeNormal2D();
	ChargedHitActors.Reset();
	ChargedWaveIndex = 0;
	ChargedWaveStartTime = GetWorld()->GetTimeSeconds();

	// 동작: 머리 위로 들고 있던 검을 정면 바닥으로 내려찍는다 (GetWeaponPitch). 휘두르기 대신 정면 고정.
	ChargedSlamTime = GetWorld()->GetTimeSeconds();
	StartWeaponSwing(0.f, 0.f, 0.1f);
	PlayAttackSound(ChargedSound ? ChargedSound.Get() : MeleeSound.Get());
	// 모여 있던 알갱이를 바깥으로 터뜨린다 (방출)
	ChargeBurstTime = GetWorld()->GetTimeSeconds();

	// 첫 파도는 바로 낸다
	UpdateChargedWaves();
	const int32 HitCount = ChargedHitActors.Num();

	CurrentMeleeCooldown = ChargedCooldown;
	MeleeReadyTime = GetWorld()->GetTimeSeconds() + CurrentMeleeCooldown;
	// 차징 공격은 콤보를 끊는다. 다음 클릭은 1타부터.
	ComboIndex = 0;
	LastComboTime = -100.0;
	LastMeleeAttack = EMeleeAttackKind::Charged;

	ReceiveMeleeAttack(HitCount);
}

void APlayerCharacter::UpdateChargedWaves()
{
	const double Now = GetWorld()->GetTimeSeconds();
	while (ChargedWaveIndex < ChargedWaveCount && Now >= ChargedWaveStartTime + ChargedWaveIndex * ChargedWaveInterval)
	{
		PerformChargedWave(ChargedWaveIndex);
		++ChargedWaveIndex;
	}
}

void APlayerCharacter::PerformChargedWave(int32 Index)
{
	// 범위 (헤더의 ChargedFirstScale 설명 참고):
	// 파도 0 = 플레이어 앞 첫 직사각형(대시 베기 범위 x 0.75). 파도 i = 뒤쪽 변은 플레이어 위치에 두고 앞과 양옆으로 i x Step 커진
	// 직사각형의 ㄷ자 테두리 띠. 좌표는 플레이어(떼는 순간) 기준: U = 공격 방향 거리, V = 옆 거리(절댓값).
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ChargedForward);
	// 앞쪽은 ChargedForwardScale배로 커진다(첫 타 길이에 이미 곱해져 있음). 옆은 그대로.
	const float ForwardStep = ChargedRingStep * ChargedForwardScale;
	const float OuterU = GetChargedFirstLength() + ForwardStep * Index;
	const float OuterV = GetChargedFirstHalfWidth() + ChargedRingStep * Index;
	const float InnerU = OuterU - ForwardStep;
	const float InnerV = OuterV - ChargedRingStep;
	const FVector QueryCenter = ChargedOrigin + ChargedForward * (OuterU * 0.5f);
	const TSubclassOf<UDamageType> DamageType = ChargedDamageType ? ChargedDamageType : MeleeDamageType;

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerChargedWave), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, QueryCenter, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(FVector2D(OuterU * 0.5f, OuterV).Size() + 100.f), Params);
	TSet<AActor*> WaveHits;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == this || !IsDamageableTarget(Target) || WaveHits.Contains(Target))
		{
			continue;
		}
		// 몸이 걸치면 맞도록 대상 캡슐 반지름만큼 여유를 준다 (다른 근접 판정과 같은 기준).
		// 바깥: 몸이 바깥 직사각형(뒤쪽 변 = 플레이어 위치)에 걸치면 맞음.
		// 안쪽: 몸 전체가 안쪽(이전 파도의) 직사각형 안에 들어가 있으면 이번 띠가 아니다. 뒤쪽 변은 같으므로 앞과 옆만 본다.
		const FVector Offset = (Target->GetActorLocation() - ChargedOrigin) * FVector(1.f, 1.f, 0.f);
		const float LocalU = FVector::DotProduct(Offset, ChargedForward);
		const float SideSigned = FVector::DotProduct(Offset, Right);
		const float LocalV = FMath::Abs(SideSigned);
		const float TargetRadius = Target->GetSimpleCollisionRadius();
		if (LocalU < -TargetRadius || LocalU > OuterU + TargetRadius || LocalV > OuterV + TargetRadius)
		{
			continue;
		}
		const bool bInFrontBand = LocalU > InnerU - TargetRadius;
		if (Index > 0 && !bInFrontBand && LocalV <= InnerV - TargetRadius)
		{
			continue;
		}
		WaveHits.Add(Target);
		ChargedHitActors.Add(Target);
		// 첫 타와 앞 띠는 앞으로, 옆 띠는 옆으로 밀어낸다: 다음 파도의 띠 쪽으로 날아가게
		FVector Push = ChargedForward;
		if (Index > 0 && !bInFrontBand)
		{
			Push = Right * (SideSigned >= 0.f ? 1.f : -1.f);
		}
		const FHitResult Hit(Target, Overlap.GetComponent(), Target->GetActorLocation(), -Push);
		UGameplayStatics::ApplyPointDamage(Target, MeleeDamage * ChargedDamageMultiplier, Push, Hit, GetController(), this, DamageType);
	}

	// 연출: 바닥이 번쩍이고(첫 타는 직사각형, 파도는 ㄷ자 테두리 띠), 화면이 울린다.
	// (산탄의 부채꼴 폭발 효과는 차징과 모양이 맞지 않아 쓰지 않는다 — 피드백)
	const float FeetZ = ChargedOrigin.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (AAreaIndicator* Wave = AAreaIndicator::Spawn(GetWorld(), AreaIndicatorClass))
	{
		if (Index == 0)
		{
			Wave->ShowRect(ChargedOrigin, ChargedForward, FeetZ, OuterU, OuterV, 0.35f, EAreaIndicatorMode::Flash, ChargedWaveColor);
		}
		else
		{
			Wave->ShowRectBand(ChargedOrigin, ChargedForward, FeetZ, OuterU, OuterV, ChargedRingStep, 0.35f, EAreaIndicatorMode::Flash, ChargedWaveColor,
				ForwardStep);
		}
	}
	if (Index > 0)
	{
		PlayAttackSound(ChargedWaveSound);
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->ClientStartCameraShake(UTopDownHitShake::StaticClass(), 0.5f + 0.25f * Index);
	}
}

namespace
{
	// 방출(차징 공격 때 알갱이가 터져 나가는) 시간
	constexpr float ChargeBurstDuration = 0.35f;
}

bool APlayerCharacter::IsChargeMoteVisible() const
{
	return IsChargingMelee() || GetNow() - ChargeBurstTime < ChargeBurstDuration;
}

void APlayerCharacter::UpdateChargeVisuals(float DeltaSeconds)
{
	const bool bCharging = IsChargingMelee();

	// 카메라: 차징 중에는 살짝 다가가고, 떼면 부드럽게 돌아온다
	ChargeZoomAlpha = FMath::FInterpTo(ChargeZoomAlpha, bCharging ? 1.f : 0.f, DeltaSeconds, bCharging ? 4.f : 8.f);
	if (BaseArmLength > 0.f)
	{
		// 필살기 와이드: 필살기 컴포넌트가 정한 배율을 곱한다 (차징 줌과 같이 쓰므로 팔 길이는 여기 한 곳에서만 정한다)
		const float WideScale = Ultimate ? Ultimate->GetArmLengthScale() : 1.f;
		CameraBoom->TargetArmLength = BaseArmLength * (1.f - ChargeZoomAmount * ChargeZoomAlpha) * WideScale;
	}

	const bool bVisible = IsChargeMoteVisible();
	if (ChargeMotes->IsVisible() != bVisible)
	{
		ChargeMotes->SetVisibility(bVisible);
	}
	if (!bVisible || ChargeMotes->GetInstanceCount() == 0)
	{
		return;
	}

	const int32 Count = ChargeMotes->GetInstanceCount();
	const float BurstT = static_cast<float>(GetNow() - ChargeBurstTime) / ChargeBurstDuration;
	const bool bBurst = !bCharging && BurstT >= 0.f && BurstT < 1.f;
	// 다 차면 더 빠르게 모여든다
	MoteClock += DeltaSeconds * (GetMeleeChargeRatio() >= 1.f ? 2.6f : 1.6f);
	for (int32 i = 0; i < Count; ++i)
	{
		// 알갱이마다 고정된 방향(황금각으로 고르게)과 위상
		const float Angle = i * 137.5f;
		const FVector Dir = FVector::ForwardVector.RotateAngleAxis(Angle, FVector::UpVector);
		const float Height = -30.f + 70.f * FMath::Frac(i * 0.618f);
		float Radius;
		float Scale;
		if (bBurst)
		{
			// 방출: 몸에서 바깥으로 빠르게 터져 나가며 작아진다
			Radius = 20.f + ChargeMoteRadius * 2.2f * (1.f - FMath::Square(1.f - BurstT));
			Scale = ChargeMoteSize * (1.f - BurstT) * 1.4f;
		}
		else
		{
			// 모여듦: 바깥에서 몸쪽으로 빨려 들어가고, 가까울수록 커진다
			const float P = FMath::Frac(MoteClock + static_cast<float>(i) / Count);
			Radius = ChargeMoteRadius * FMath::Pow(1.f - P, 1.5f) + 15.f;
			Scale = ChargeMoteSize * (0.4f + 0.8f * P);
		}
		const FVector Location = Dir * Radius + FVector(0.f, 0.f, Height);
		ChargeMotes->UpdateInstanceTransform(i, FTransform(FRotator(MoteClock * 200.f + Angle, Angle, 0.f), Location, FVector(Scale / 100.f)),
			false, i == Count - 1, true);
	}
}

bool APlayerCharacter::CanAcceptShotgunAmmo() const
{
	return GetShotgunAmmo() < ShotgunMagazine;
}

bool APlayerCharacter::AddShotgunAmmo(int32 Count)
{
	if (!CanAcceptShotgunAmmo() || Count <= 0)
	{
		return false;
	}
	const int32 Current = GetShotgunAmmo();
	// 재장전 중(탄 0)이면 재장전을 바로 끝낸다. 아니면 받은 만큼만 채운다.
	ShotgunAmmo = Current <= 0 ? ShotgunMagazine : FMath::Min(ShotgunMagazine, Current + Count);
	ShotgunReadyTime = GetNow();
	return true;
}

void APlayerCharacter::StartShotgunBurning(float Duration)
{
	ShotgunBurnDuration = FMath::Max(0.1f, Duration);
	ShotgunBurnEndTime = GetNow() + ShotgunBurnDuration;
	// 먹는 순간 탄창을 채우고 재장전을 끝낸다
	ShotgunAmmo = ShotgunMagazine;
	ShotgunReadyTime = GetNow();
	UpdateShotgunBurnSound();
}

bool APlayerCharacter::IsShotgunBurning() const
{
	return GetNow() < ShotgunBurnEndTime;
}

float APlayerCharacter::GetShotgunBurnRatio() const
{
	return FMath::Clamp(static_cast<float>(ShotgunBurnEndTime - GetNow()) / ShotgunBurnDuration, 0.f, 1.f);
}

void APlayerCharacter::UpdateShotgunBurnSound()
{
	// 불타는 동안만 장작 타는 소리를 반복한다 (차징 루프음과 같은 방식)
	const bool bWant = IsShotgunBurning() && !HealthComponent->IsDead();
	if (bWant && !bBurnSoundActive)
	{
		bBurnSoundActive = true;
		if (ShotgunBurnLoopSound)
		{
			BurnAudio = UGameplayStatics::SpawnSoundAttached(ShotgunBurnLoopSound, GetRootComponent(), NAME_None, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, true);
			if (BurnAudio)
			{
				BurnAudio->FadeIn(0.2f);
			}
		}
	}
	else if (!bWant && bBurnSoundActive)
	{
		bBurnSoundActive = false;
		if (BurnAudio)
		{
			BurnAudio->FadeOut(0.4f, 0.f);
			BurnAudio = nullptr;
		}
	}
}

int32 APlayerCharacter::GetShotgunAmmo() const
{
	// 탄창이 비었어도 재장전 시간이 지났으면 가득 찬 것으로 본다
	return (ShotgunAmmo <= 0 && GetNow() >= ShotgunReadyTime) ? ShotgunMagazine : ShotgunAmmo;
}

bool APlayerCharacter::DashSlash()
{
	if (!CanAct() || !IsDashing() || bDashSlashUsed)
	{
		return false;
	}
	bDashSlashUsed = true;

	// 판정: 대시 시작점에서 대시 방향으로 DashDistance x 배율만큼의 선분, 양옆 DashSlashHalfWidth x 배율(+ 대상 캡슐 반지름).
	// 이미 지나온 곳과 앞으로 지나갈 곳을 한 번에 정한다. 데미지는 이 대상들에게 0.5초 동안 5번 나눠 넣는다(UpdateDashSlashTicks).
	const float Length = DashDistance * DashSlashRangeScale;
	const float HalfWidth = DashSlashHalfWidth * DashSlashRangeScale;
	const FVector Start = DashStartLocation;
	const FVector End = DashStartLocation + DashDirection * Length;
	const FVector Mid = (Start + End) * 0.5f;

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerDashSlash), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Mid, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Length * 0.5f + HalfWidth + 100.f), Params);

	TSet<AActor*> HitActors;
	DashSlashTargets.Reset();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == this || !IsDamageableTarget(Target) || HitActors.Contains(Target))
		{
			continue;
		}
		const FVector Location = Target->GetActorLocation();
		const FVector Closest = FMath::ClosestPointOnSegment(FVector(Location.X, Location.Y, Start.Z), Start, End);
		if (FVector::Dist2D(Closest, Location) > HalfWidth + Target->GetSimpleCollisionRadius())
		{
			continue;
		}
		HitActors.Add(Target);
		DashSlashTargets.Add(Target);
	}
	DashSlashStartTime = GetNow();
	DashSlashTickIndex = 0;
	DashSlashTicksWithHit = 0;
	UpdateDashSlashTicks();

	// 연출: 대시 경로를 따라 바람을 가르는 선 여러 개 + 날카로운 소리 (바닥 직사각형 표시는 쓰지 않는다)
	AMeshBurst::SpawnBurst(GetWorld(), DashSlashLinesClass, FVector(Mid.X, Mid.Y, GetActorLocation().Z), DashDirection);
	PlayAttackSound(DashSlashSound ? DashSlashSound.Get() : MeleeSound.Get());
	// 지나가며 한 번에 크게 베는 동작
	StartWeaponSwing(100.f, -100.f, 0.1f);

	LastMeleeAttack = EMeleeAttackKind::DashSlash;
	ReceiveMeleeAttack(HitActors.Num());
	return true;
}

void APlayerCharacter::UpdateDashSlashTicks()
{
	// 대시 베기 데미지를 DashSlashTickDuration 동안 DashSlashTickCount번으로 나눠 넣는다 (첫 틱은 즉시).
	// 틱마다 맞은 적의 피격 연출(번쩍·휘청·불똥)이 따로 나와 "티디디딕" 하고 여러 번 베는 느낌이 난다.
	const int32 Count = FMath::Max(1, DashSlashTickCount);
	const double Interval = DashSlashTickDuration / Count;
	const float TickDamage = DashSlashDamage / Count;
	const TSubclassOf<UDamageType> DamageType = DashSlashDamageType ? DashSlashDamageType : MeleeDamageType;
	while (DashSlashTickIndex < Count && GetNow() >= DashSlashStartTime + Interval * DashSlashTickIndex)
	{
		int32 HitThisTick = 0;
		for (const TWeakObjectPtr<AActor>& Weak : DashSlashTargets)
		{
			AActor* Target = Weak.Get();
			if (!Target || !IsDamageableTarget(Target))
			{
				continue;
			}
			const FHitResult Hit(Target, nullptr, Target->GetActorLocation(), -DashDirection);
			UGameplayStatics::ApplyPointDamage(Target, TickDamage, DashDirection, Hit, GetController(), this, DamageType);
			++HitThisTick;
		}
		if (HitThisTick > 0)
		{
			++DashSlashTicksWithHit;
		}
		// "딕"은 베인 적이 있는 틱에만 낸다 (아무도 없는데 "티디디딕"이 나던 버그)
		if (HitThisTick > 0 && DashSlashTickSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DashSlashTickSound, GetActorLocation());
		}
		++DashSlashTickIndex;
	}
}

int32 APlayerCharacter::ApplyEllipseDamage(float ForwardRadius, float SideRadius, float Damage, TSubclassOf<UDamageType> DamageType)
{
	UWorld* World = GetWorld();
	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);

	// 1) 타원의 긴 반지름을 반경으로 하는 구 안의 Pawn을 모두 찾는다. (반타원은 이 구 안에 완전히 들어간다)
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerMelee), false, this);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(FMath::Max(ForwardRadius, SideRadius) + 100.f), Params);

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
		const float TargetRadius = Target->GetSimpleCollisionRadius();
		const float A = ForwardRadius + TargetRadius;
		const float B = SideRadius + TargetRadius;
		if (FMath::Square(LocalX / A) + FMath::Square(LocalY / B) > 1.f)
		{
			continue;
		}

		const FVector ToTarget = Offset.GetSafeNormal2D();
		HitActors.Add(Target);
		const FHitResult Hit(Target, Overlap.GetComponent(), Target->GetActorLocation(), -ToTarget);
		UGameplayStatics::ApplyPointDamage(Target, Damage, ToTarget, Hit, GetController(), this, DamageType);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugAttacks)
	{
		// 판정 범위인 전방 반타원을 선분으로 그린다. (대상 캡슐만큼 늘린 범위가 아니라 설정한 반지름 그대로)
		auto EllipsePoint = [&](float AngleDeg)
		{
			const float Rad = FMath::DegreesToRadians(AngleDeg);
			return Origin + Forward * (ForwardRadius * FMath::Cos(Rad)) + Right * (SideRadius * FMath::Sin(Rad));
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
	return HitActors.Num();
}

int32 APlayerCharacter::ApplyCircleDamage(float Radius, float Damage, TSubclassOf<UDamageType> DamageType)
{
	const FVector Origin = GetActorLocation();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerSpin), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius + 100.f), Params);

	TSet<AActor*> HitActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == this || !IsDamageableTarget(Target) || HitActors.Contains(Target))
		{
			continue;
		}
		const FVector Offset = (Target->GetActorLocation() - Origin) * FVector(1.f, 1.f, 0.f);
		if (Offset.Size() > Radius + Target->GetSimpleCollisionRadius())
		{
			continue;
		}
		// 바깥쪽으로 밀어낸다
		const FVector Direction = Offset.IsNearlyZero() ? GetActorForwardVector() : Offset.GetSafeNormal2D();
		HitActors.Add(Target);
		const FHitResult Hit(Target, Overlap.GetComponent(), Target->GetActorLocation(), -Direction);
		UGameplayStatics::ApplyPointDamage(Target, Damage, Direction, Hit, GetController(), this, DamageType);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugAttacks)
	{
		DrawDebugCircle(GetWorld(), Origin, Radius, 32, FColor::Orange, false, 0.5f, 0, 2.f, FVector::ForwardVector, FVector::RightVector, false);
	}
#endif
	return HitActors.Num();
}

void APlayerCharacter::PlaySlashArc(const FVector2D& SizeCm, float StartFrac, float Sweep, bool bReverse, float SweepTime, const FLinearColor& Color)
{
	// 월드 위젯은 1픽셀 = 1cm. 판정 범위와 같은 크기로 맞춘다.
	SlashArc->SetDrawSize(SizeCm);
	// 판정에 쓴 방향(지금 바라보는 방향)으로 호를 고정한다. 바닥에 눕힌 Pitch 90에 공격 방향 Yaw를 더한 회전.
	const FQuat AttackYaw(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	SlashArc->SetWorldRotation((AttackYaw * FQuat(FRotator(90.f, 0.f, 0.f))).Rotator());
	// 바닥의 판정 범위 호는 기본으로 끈다: 검 궤적과 겹쳐 오히려 잘 안 보인다는 피드백. bShowSlashArc로 다시 켤 수 있다.
	SlashArc->SetVisibility(bShowSlashArc, true);
	if (!bShowSlashArc)
	{
		return;
	}
	if (USlashArcWidget* Arc = Cast<USlashArcWidget>(SlashArc->GetUserWidgetObject()))
	{
		Arc->Play(StartFrac, Sweep, bReverse, SweepTime, Color);
	}
}

void APlayerCharacter::PlayAttackSound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}
void APlayerCharacter::FireShotgun()
{
	// 탄창: ShotgunMagazine발을 ShotgunShotInterval 간격으로 연달아 쏘고, 다 쓰면 ShotgunCooldown 동안 재장전한다.
	const double Now = GetNow();
	ShotgunAmmo = GetShotgunAmmo();
	if (!CanAct() || ShotgunAmmo <= 0 || Now < ShotgunNextShotTime)
	{
		return;
	}
	FaceCursorForAttack();
	ShotgunNextShotTime = Now + ShotgunShotInterval;
	// 불타는 탄약 중에는 탄이 줄지 않는다 (재장전 없이 연사 간격마다 계속 쏜다)
	if (!IsShotgunBurning())
	{
		--ShotgunAmmo;
		if (ShotgunAmmo <= 0)
		{
			ShotgunReadyTime = Now + ShotgunCooldown;
		}
	}

	UWorld* World = GetWorld();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();

	// 반동으로 살짝 뒤로 밀린다 (XY만, 위로 뜨지 않게)
	if (ShotgunRecoilPush > 0.f)
	{
		LaunchCharacter(-Forward * ShotgunRecoilPush, true, false);
	}
	// 캡슐 바깥에서 쏘기 시작한다. 캡슐 안에서 시작하면 다른 액터와 붙어 있을 때 판정이 어긋날 수 있다.
	const FVector Start = GetActorLocation() + Forward * GetCapsuleComponent()->GetScaledCapsuleRadius();

	TArray<FVector> PelletEnds;
	PelletEnds.Reserve(PelletCount);

	for (int32 i = 0; i < PelletCount; ++i)
	{
		// 부채꼴을 균등하게 나눈다. 한 발이면 정면으로 쏜다. (예전 히트스캔 레이와 같은 방향)
		const float Alpha = PelletCount > 1 ? static_cast<float>(i) / (PelletCount - 1) : 0.5f;
		const float Angle = FMath::Lerp(-ShotgunSpreadAngle * 0.5f, ShotgunSpreadAngle * 0.5f, Alpha);
		const FVector Direction = Forward.RotateAngleAxis(Angle, FVector::UpVector);
		PelletEnds.Add(Start + Direction * ShotgunRange);

		// 판정은 투사체가 날아가면서 한다. 데미지는 발마다 들어가고, 연출 묶기는 HitReactionComponent가 맡는다.
		if (PelletClass)
		{
			const FTransform SpawnTransform(Direction.Rotation(), Start);
			if (AShotgunPellet* Pellet = World->SpawnActorDeferred<AShotgunPellet>(PelletClass, SpawnTransform, this, this,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Pellet->InitPellet(PelletDamage, ShotgunDamageType, Direction, ShotgunRange);
				Pellet->FinishSpawning(SpawnTransform);
			}
		}

#if ENABLE_DRAW_DEBUG
		if (bDrawDebugAttacks)
		{
			DrawDebugLine(World, Start, PelletEnds.Last(), FColor::Green, false, 0.5f, 0, 1.5f);
		}
#endif
	}

	if (ShotgunSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ShotgunSound, Start);
	}

	// 연출: 근접 무기 대신 샷건이 나타나고, 반동으로 총구와 몸이 뒤로 젖혀진다 (ApplyVisualPose)
	ShotgunFireTime = GetNow();
	ApplyVisualPose();
	// 총이 보이는 자세가 된 뒤에 총구·약실 위치를 잡는다
	SpawnShotgunEffects(Forward);

	ReceiveShotgunFired(PelletEnds);
}

FVector APlayerCharacter::GetShotgunMuzzleLocation() const
{
	// 총 메시의 앞(+X) 끝 가운데. 메시가 없으면 캡슐 앞.
	if (ShotgunMesh && ShotgunMesh->GetStaticMesh())
	{
		const FBoxSphereBounds Bounds = ShotgunMesh->GetStaticMesh()->GetBounds();
		const FVector Local(Bounds.Origin.X + Bounds.BoxExtent.X, Bounds.Origin.Y, Bounds.Origin.Z);
		return ShotgunMesh->GetComponentTransform().TransformPosition(Local);
	}
	return GetActorLocation() + GetActorForwardVector() * GetCapsuleComponent()->GetScaledCapsuleRadius();
}

void APlayerCharacter::SpawnShotgunEffects(const FVector& Forward)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// 총구 연기: 총구 앞으로 퍼지며 피어오른다
	if (MuzzleSmokeClass)
	{
		AMeshBurst::SpawnBurst(World, MuzzleSmokeClass, GetShotgunMuzzleLocation(), Forward);
	}
	// 탄피: 총 가운데(약실)에서 오른쪽 위로 튀어나와 뒤로 떨어진다
	if (ShellCasingClass && ShotgunMesh)
	{
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
		const FVector Port = ShotgunMesh->Bounds.Origin + Right * 6.f;
		const FVector Velocity = Forward * ShellEjectVelocity.X * FMath::FRandRange(0.7f, 1.3f)
			+ Right * ShellEjectVelocity.Y * FMath::FRandRange(0.8f, 1.2f)
			+ FVector::UpVector * ShellEjectVelocity.Z * FMath::FRandRange(0.85f, 1.15f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AShellCasing* Shell = World->SpawnActor<AShellCasing>(ShellCasingClass,
			FTransform(FRotator(0.f, Forward.Rotation().Yaw + 90.f, 0.f), Port), Params))
		{
			const float FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Shell->Init(Velocity, FeetZ);
			LastShellCasing = Shell;
		}
	}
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
	// 대시하는 동안 적(Pawn)을 뚫고 지나간다. 막히면 대시 거리가 들쭉날쭉하고, 무리 사이를 빠져나가는 용도로 쓸 수 없다.
	// 대시가 끝나면 Tick에서 되돌린다(벽은 WorldStatic이라 그대로 막힌다).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	bDashPassThrough = true;
	// 대시 베기 판정용: 이번 대시의 경로
	DashStartLocation = GetActorLocation();
	DashDirection = Direction;
	bDashSlashUsed = false;
	// 차징은 유지한다 (피드백: 차징한 채로 대시해서 자리를 잡고 내려찍을 수 있게)

	if (DashSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DashSound, GetActorLocation());
	}

	// 이펙트: 출발 자리 발밑에서 뒤로 흙먼지, 그리고 대시하는 동안 바람 줄기(UpdateDashTrail)
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 8.f);
	AMeshBurst::SpawnBurst(GetWorld(), DashDustClass, Feet, -Direction);
	NextDashTrailTime = GetWorld()->GetTimeSeconds();
	UpdateDashTrail();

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
	DashSlashTargets.Reset();
	if (bDashPassThrough)
	{
		bDashPassThrough = false;
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	ResetMeleeCharge();
	UpdateChargeHum();
	ShotgunBurnEndTime = -100.0;

	Super::HandleDeath(Killer);
	UpdateShotgunBurnSound();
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
