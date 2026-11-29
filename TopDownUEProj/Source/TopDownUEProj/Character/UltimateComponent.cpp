#include "Character/UltimateComponent.h"

#include "TopDownUEProj.h"
#include "Camera/CameraComponent.h"
#include "Character/PlayerCharacter.h"
#include "Combat/GroundScar.h"
#include "Combat/HealthComponent.h"
#include "Combat/MeshBurst.h"
#include "Combat/TopDownCameraShake.h"
#include "Combat/UltimateThrust.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
	// 옥스 자세: 검 손잡이를 머리 옆(오른쪽 위)으로 들고 칼끝이 상대를 향해 살짝 아래를 본다 (캐릭터 기준 좌표, cm)
	const FVector OchsOffset(-20.f, 32.f, 55.f);
	constexpr float OchsPitch = -10.f;
	constexpr float OchsRaiseTime = 0.2f;
	// 찌르기: 앞으로 쭉 내지른 위치, 내지르는 시간, 유지, 돌아오는 시간
	const FVector LungeOffset(95.f, 0.f, 20.f);
	constexpr float LungeTime = 0.06f;
	constexpr float LungeHold = 0.3f;
	constexpr float LungeReturn = 0.3f;

	const FName PlayerUVParam(TEXT("PlayerUV"));
	const FName AimDirParam(TEXT("AimDirUV"));
	const FName BandWidthParam(TEXT("BandWidth"));
	const FName StrengthParam(TEXT("Strength"));
	const FName AspectParam(TEXT("Aspect"));
}

UUltimateComponent::UUltimateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UUltimateComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	OwnerPlayer = Cast<APlayerCharacter>(Owner);
	SpringArm = Owner->FindComponentByClass<USpringArmComponent>();
	Camera = Owner->FindComponentByClass<UCameraComponent>();

	// 검으로 모이는 별빛(은하수 소용돌이)과 블랙홀 유입 줄기: 월드 좌표로 위치를 넣는 인스턴스 메시 두 층
	Motes = CreateMoteLayer(TEXT("UltimateMotes"), MoteMaterial, MoteCount);
	InfallMotes = CreateMoteLayer(TEXT("UltimateInfall"), InfallMaterial ? InfallMaterial.Get() : MoteMaterial.Get(), InfallCount);

	// 화면 연출: 카메라에 블렌더블로 걸어 두고 가중치로 켜고 끈다
	if (FocusMaterial && Camera)
	{
		FocusMID = UMaterialInstanceDynamic::Create(FocusMaterial, this);
		Camera->PostProcessSettings.AddBlendable(FocusMID, 0.f);
	}

	// 진공(소리 줄이기): 런타임 사운드 믹스 하나로 대상 SoundClass의 볼륨을 덮어쓴다
	DuckMix = NewObject<USoundMix>(this);
	DuckClassResolved = DuckSoundClass;
	if (!DuckClassResolved)
	{
		DuckClassResolved = Cast<USoundClass>(GetDefault<UAudioSettings>()->DefaultSoundClassName.TryLoad());
	}
}

UInstancedStaticMeshComponent* UUltimateComponent::CreateMoteLayer(const TCHAR* Name, UMaterialInterface* Material, int32 Count)
{
	if (!MoteMesh || Count <= 0)
	{
		return nullptr;
	}
	AActor* Owner = GetOwner();
	UInstancedStaticMeshComponent* Layer = NewObject<UInstancedStaticMeshComponent>(Owner, Name);
	Layer->SetupAttachment(Owner->GetRootComponent());
	Layer->SetUsingAbsoluteLocation(true);
	Layer->SetUsingAbsoluteRotation(true);
	Layer->SetUsingAbsoluteScale(true);
	Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Layer->SetGenerateOverlapEvents(false);
	Layer->SetCastShadow(false);
	Layer->SetCanEverAffectNavigation(false);
	Layer->SetStaticMesh(MoteMesh);
	if (Material)
	{
		Layer->SetMaterial(0, Material);
	}
	Layer->RegisterComponent();
	Layer->SetWorldLocation(FVector::ZeroVector);
	TArray<FTransform> Instances;
	for (int32 i = 0; i < Count; ++i)
	{
		Instances.Add(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector::ZeroVector));
	}
	Layer->AddInstances(Instances, false);
	Layer->SetVisibility(false);
	return Layer;
}

void UUltimateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 연출 도중 끝나도 소리가 줄어든 채로 남지 않게
	if (bDuckPushed && DuckMix)
	{
		UGameplayStatics::ClearSoundMixClassOverride(this, DuckMix, DuckClassResolved, 0.f);
		UGameplayStatics::PopSoundMixModifier(this, DuckMix);
		bDuckPushed = false;
	}
	Super::EndPlay(EndPlayReason);
}

float UUltimateComponent::GetDuckVolume() const
{
	const float T = GetPhaseTime();
	if (Phase == EUltimatePhase::Charging)
	{
		// 태풍의 눈: 소용돌이 동안 DuckEyeLevel까지 천천히 줄다가, 눈에 들어서는 순간(찌르기 DuckSilentLead초 전) 뚝 끊겨 무음
		const float Eye = FMath::Max(0.01f, ChargeTime - DuckSilentLead);
		if (T < Eye)
		{
			return FMath::Lerp(1.f, DuckEyeLevel, FMath::SmoothStep(0.f, Eye, T));
		}
		return DuckEyeLevel * (1.f - FMath::Clamp((T - Eye) / DuckEyeDropTime, 0.f, 1.f));
	}
	if (Phase == EUltimatePhase::Released)
	{
		// 찌르기의 파열음과 함께 서서히 돌아온다
		return FMath::SmoothStep(0.f, DuckRestoreTime, T - ChargeTime);
	}
	return 1.f;
}

void UUltimateComponent::UpdateDuck()
{
	if (!DuckMix || !DuckClassResolved)
	{
		return;
	}
	if (Phase != EUltimatePhase::Idle)
	{
		if (!bDuckPushed)
		{
			UGameplayStatics::PushSoundMixModifier(this, DuckMix);
			bDuckPushed = true;
		}
		UGameplayStatics::SetSoundMixClassOverride(this, DuckMix, DuckClassResolved, GetDuckVolume(), 1.f, 0.f, true);
	}
	else if (bDuckPushed)
	{
		UGameplayStatics::ClearSoundMixClassOverride(this, DuckMix, DuckClassResolved, 0.f);
		UGameplayStatics::PopSoundMixModifier(this, DuckMix);
		bDuckPushed = false;
	}
}

void UUltimateComponent::PerformGlint()
{
	// "파칭": 칼끝이 번쩍이고 진공 속에서 "피칭"만 또렷하게 들린다
	bGlintDone = true;
	const FVector Tip = OwnerPlayer ? OwnerPlayer->GetSwordTipLocation() : GetStrikeOrigin();
	AMeshBurst::SpawnBurst(GetWorld(), GlintEffectClass, Tip, AimDirection);
	if (PingSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PingSound, Tip);
	}
}

void UUltimateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Update(DeltaTime);
}

void UUltimateComponent::AddCharge(float Points)
{
	const bool bWasReady = GetChargeRatio() >= 1.f;
	Charge = FMath::Min(ChargeRequired, Charge + FMath::Max(0.f, Points));
	if (!bWasReady && GetChargeRatio() >= 1.f && ReadySound)
	{
		UGameplayStatics::PlaySound2D(this, ReadySound);
	}
}

float UUltimateComponent::GetPhaseTime() const
{
	const UWorld* World = GetWorld();
	return World ? static_cast<float>(World->GetTimeSeconds() - StartTime) : 0.f;
}

bool UUltimateComponent::TryActivate(const FVector& AimPoint)
{
	if (!IsReady() || !OwnerPlayer)
	{
		return false;
	}
	AActor* Owner = GetOwner();
	AimDirection = (AimPoint - Owner->GetActorLocation()).GetSafeNormal2D();
	if (AimDirection.IsNearlyZero())
	{
		AimDirection = Owner->GetActorForwardVector().GetSafeNormal2D();
	}
	Owner->SetActorRotation(FRotator(0.f, AimDirection.Rotation().Yaw, 0.f));
	OwnerPlayer->GetCharacterMovement()->StopMovementImmediately();

	Charge = 0.f;
	Phase = EUltimatePhase::Charging;
	StartTime = GetWorld()->GetTimeSeconds();
	bThrustDone = false;
	bWindDone = false;
	bGlintDone = false;
	bAftermathDone = false;
	LastAftermathHits = 0;
	LastThrustHits = 0;
	LastWindHits = 0;
	// 연출 중에는 맞지 않는다 (기를 모으다 끊기면 필살기가 허무해진다)
	if (UHealthComponent* Health = OwnerPlayer->GetHealthComponent())
	{
		Health->GrantInvincibility(ChargeTime + WindDelay + AftermathDelay + RecoverTime);
	}
	if (ChargeSound)
	{
		ChargeAudio = UGameplayStatics::SpawnSoundAttached(ChargeSound, Owner->GetRootComponent());
	}
	UE_LOG(LogTopDown, Log, TEXT("필살기 시작: 방향 %s"), *AimDirection.ToCompactString());
	Update(0.f);
	return true;
}

bool UUltimateComponent::LocksActions() const
{
	if (Phase == EUltimatePhase::Charging)
	{
		return true;
	}
	return Phase == EUltimatePhase::Released && GetPhaseTime() - ChargeTime < WindDelay + 0.15f;
}

bool UUltimateComponent::OverridesWeaponPose() const
{
	return Phase == EUltimatePhase::Charging
		|| (Phase == EUltimatePhase::Released && GetPhaseTime() - ChargeTime < LungeTime + LungeHold + LungeReturn);
}

float UUltimateComponent::GetWeaponWorldYaw() const
{
	return AimDirection.Rotation().Yaw;
}

float UUltimateComponent::GetWeaponPitch() const
{
	const float T = GetPhaseTime();
	if (Phase == EUltimatePhase::Charging)
	{
		return OchsPitch * FMath::SmoothStep(0.f, 1.f, FMath::Clamp(T / OchsRaiseTime, 0.f, 1.f));
	}
	// 찌르는 순간 칼끝을 수평으로
	return FMath::Lerp(OchsPitch, 0.f, FMath::Clamp((T - ChargeTime) / LungeTime, 0.f, 1.f));
}

FVector UUltimateComponent::GetWeaponOffset() const
{
	const float T = GetPhaseTime();
	if (Phase == EUltimatePhase::Charging)
	{
		return OchsOffset * FMath::SmoothStep(0.f, 1.f, FMath::Clamp(T / OchsRaiseTime, 0.f, 1.f));
	}
	if (Phase == EUltimatePhase::Released)
	{
		const float R = T - ChargeTime;
		if (R < LungeTime)
		{
			return FMath::Lerp(OchsOffset, LungeOffset, 1.f - FMath::Square(1.f - R / LungeTime));
		}
		if (R < LungeTime + LungeHold)
		{
			return LungeOffset;
		}
		return LungeOffset * (1.f - FMath::SmoothStep(0.f, 1.f, FMath::Clamp((R - LungeTime - LungeHold) / LungeReturn, 0.f, 1.f)));
	}
	return FVector::ZeroVector;
}

bool UUltimateComponent::AreMotesVisible() const
{
	return (Motes && Motes->IsVisible()) || (InfallMotes && InfallMotes->IsVisible());
}

FVector UUltimateComponent::GetStrikeOrigin() const
{
	// 칼끝 높이(가슴~어깨)에서 조준 방향으로
	return GetOwner()->GetActorLocation() + AimDirection * 40.f + FVector(0.f, 0.f, 30.f);
}

void UUltimateComponent::Update(float DeltaSeconds)
{
	const float T = GetPhaseTime();
	// 기를 모으기 시작하고 AimAdjustTime 동안은 커서를 따라 방향을 바꿀 수 있다 (그 뒤로는 고정: 옥스 자세로 겨눈 방향)
	FVector Cursor;
	if (Phase == EUltimatePhase::Charging && T < AimAdjustTime && OwnerPlayer && OwnerPlayer->GetCursorTarget(Cursor))
	{
		const FVector NewAim = (Cursor - GetOwner()->GetActorLocation()).GetSafeNormal2D();
		if (!NewAim.IsNearlyZero())
		{
			AimDirection = NewAim;
			GetOwner()->SetActorRotation(FRotator(0.f, AimDirection.Rotation().Yaw, 0.f));
		}
	}
	if (Phase != EUltimatePhase::Idle && !bGlintDone && T >= ChargeTime - GlintLead)
	{
		PerformGlint();
	}
	if (Phase == EUltimatePhase::Charging && T >= ChargeTime)
	{
		Phase = EUltimatePhase::Released;
	}
	if (Phase == EUltimatePhase::Released)
	{
		if (!bThrustDone)
		{
			PerformThrust();
		}
		const float R = T - ChargeTime;
		if (!bWindDone && R >= WindDelay)
		{
			PerformWind();
		}
		if (!bAftermathDone && R >= WindDelay + AftermathDelay)
		{
			PerformAftermath();
		}
		if (R >= WindDelay + AftermathDelay + RecoverTime)
		{
			Phase = EUltimatePhase::Idle;
		}
	}
	UpdateCamera(DeltaSeconds);
	UpdateFocus(DeltaSeconds);
	UpdateMotes();
	UpdateDuck();
}

void UUltimateComponent::PerformThrust()
{
	bThrustDone = true;
	LastThrustHits = DamageAlongLine(ThrustLength, ThrustHalfWidth, ThrustDamage, ThrustDamageType);

	const FVector Origin = GetStrikeOrigin();
	if (ThrustEffectClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AUltimateThrust* Effect = GetWorld()->SpawnActor<AUltimateThrust>(ThrustEffectClass, FTransform(Origin), Params))
		{
			Effect->Init(Origin, AimDirection, ThrustLength);
		}
	}
	if (ChargeAudio)
	{
		ChargeAudio->FadeOut(0.08f, 0.f);
		ChargeAudio = nullptr;
	}
	if (ThrustSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ThrustSound, Origin);
	}
	if (APlayerController* PC = OwnerPlayer ? Cast<APlayerController>(OwnerPlayer->GetController()) : nullptr)
	{
		PC->ClientStartCameraShake(UTopDownHitShake::StaticClass(), ThrustShakeScale);
	}
	UE_LOG(LogTopDown, Log, TEXT("필살기 찌르기: %d명 적중"), LastThrustHits);
}

void UUltimateComponent::PerformWind()
{
	bWindDone = true;
	LastWindHits = DamageAlongLine(WindLength, WindHalfWidth, WindDamage, WindDamageType);

	const FVector Origin = GetStrikeOrigin();
	if (WindEffectClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AUltimateThrust* Effect = GetWorld()->SpawnActor<AUltimateThrust>(WindEffectClass, FTransform(Origin), Params))
		{
			Effect->Init(Origin, AimDirection, WindLength);
		}
	}
	AMeshBurst::SpawnBurst(GetWorld(), WindLinesClass, Origin + AimDirection * (WindLength * 0.5f), AimDirection);
	if (WindSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WindSound, Origin);
	}
	if (APlayerController* PC = OwnerPlayer ? Cast<APlayerController>(OwnerPlayer->GetController()) : nullptr)
	{
		PC->ClientStartCameraShake(UTopDownHitShake::StaticClass(), WindShakeScale);
	}
	UE_LOG(LogTopDown, Log, TEXT("필살기 풍압: %d명 적중"), LastWindHits);
}

void UUltimateComponent::PerformAftermath()
{
	// 진심 펀치 뒤처럼: 화면을 휩쓰는 거대한 바람과 충격파, 날아가는 돌·흙, 크게 파인 바닥, 가장 센 진동
	bAftermathDone = true;
	LastAftermathHits = DamageAlongLine(AftermathLength, AftermathHalfWidth, AftermathDamage, AftermathDamageType);

	UWorld* World = GetWorld();
	const FVector Origin = GetStrikeOrigin();
	const float FeetZ = GetOwner()->GetActorLocation().Z - GetOwner()->GetSimpleCollisionHalfHeight();
	if (AftermathEffectClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AUltimateThrust* Effect = World->SpawnActor<AUltimateThrust>(AftermathEffectClass, FTransform(Origin), Params))
		{
			Effect->Init(Origin, AimDirection, AftermathLength);
		}
	}
	AMeshBurst::SpawnBurst(World, AftermathLinesClass, Origin + AimDirection * (AftermathLength * 0.5f), AimDirection);
	// 돌·바닥 파편: 경로를 따라 여러 곳에서 바닥 높이로 터져 바람 방향(약간 위)으로 날아간다
	for (int32 i = 0; i < DebrisBursts; ++i)
	{
		const float Along = WindLength * (0.15f + 0.75f * (DebrisBursts > 1 ? static_cast<float>(i) / (DebrisBursts - 1) : 0.5f));
		const FVector At = GetOwner()->GetActorLocation() + AimDirection * Along;
		AMeshBurst::SpawnBurst(World, DebrisClass, FVector(At.X, At.Y, FeetZ + 10.f), (AimDirection + FVector(0.f, 0.f, 0.35f)).GetSafeNormal());
	}
	// 바닥이 파인 잔상 (풍압이 지나간 길)
	if (ScarClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AGroundScar* Scar = World->SpawnActor<AGroundScar>(ScarClass, FTransform(Origin), Params))
		{
			Scar->Init(GetOwner()->GetActorLocation() + AimDirection * 60.f, AimDirection, FeetZ, WindLength, WindHalfWidth);
		}
	}
	if (AftermathSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AftermathSound, Origin);
	}
	if (APlayerController* PC = OwnerPlayer ? Cast<APlayerController>(OwnerPlayer->GetController()) : nullptr)
	{
		PC->ClientStartCameraShake(UTopDownHitShake::StaticClass(), AftermathShakeScale);
	}
	UE_LOG(LogTopDown, Log, TEXT("필살기 여파: %d명 적중"), LastAftermathHits);
}

int32 UUltimateComponent::DamageAlongLine(float Length, float HalfWidth, float Damage, TSubclassOf<UDamageType> DamageType)
{
	AActor* Owner = GetOwner();
	const FVector Origin = Owner->GetActorLocation();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, AimDirection);
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(UltimateLine), false, Owner);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin + AimDirection * (Length * 0.5f), AimDirection.ToOrientationQuat(),
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(FVector(Length * 0.5f + 150.f, HalfWidth + 150.f, 500.f)), Params);

	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		APawn* Pawn = Cast<APawn>(Overlap.GetActor());
		if (!Pawn || Pawn == Owner || Pawn->IsPlayerControlled() || Hit.Contains(Pawn))
		{
			continue;
		}
		const UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
		if (!Health || Health->IsDead())
		{
			continue;
		}
		const FVector Offset = (Pawn->GetActorLocation() - Origin) * FVector(1.f, 1.f, 0.f);
		const float Along = FVector::DotProduct(Offset, AimDirection);
		const float Side = FMath::Abs(FVector::DotProduct(Offset, Right));
		const float Radius = Pawn->GetSimpleCollisionRadius();
		if (Along < -Radius || Along > Length + Radius || Side > HalfWidth + Radius)
		{
			continue;
		}
		Hit.Add(Pawn);
		const FHitResult HitResult(Pawn, Overlap.GetComponent(), Pawn->GetActorLocation(), -AimDirection);
		UGameplayStatics::ApplyPointDamage(Pawn, Damage, AimDirection, HitResult, OwnerPlayer ? OwnerPlayer->GetController() : nullptr, Owner,
			DamageType);
	}
	return Hit.Num();
}

void UUltimateComponent::UpdateCamera(float DeltaSeconds)
{
	if (!SpringArm)
	{
		return;
	}
	// 기를 모으는 동안부터 여파가 다 끝날 때까지: 조준 방향으로 옮기고(캐릭터는 반대쪽 화면 안), 멀리 빼서(와이드) 위력 범위를 보여 준다.
	// 다 끝나면 천천히 돌아온다.
	const bool bHold = Phase == EUltimatePhase::Charging
		|| (Phase == EUltimatePhase::Released && GetPhaseTime() - ChargeTime < WindDelay + AftermathDelay + CameraHoldAfterAftermath);
	const FVector Target = bHold ? AimDirection * CameraShift : FVector::ZeroVector;
	if (DeltaSeconds > 0.f)
	{
		CameraOffset = FMath::VInterpTo(CameraOffset, Target, DeltaSeconds, bHold ? CameraInterpSpeed : CameraReturnSpeed);
		ArmLengthScale = FMath::FInterpTo(ArmLengthScale, bHold ? WideArmScale : 1.f, DeltaSeconds, bHold ? WideInterpSpeed : CameraReturnSpeed);
	}
	SpringArm->TargetOffset = CameraOffset;
}

void UUltimateComponent::UpdateFocus(float DeltaSeconds)
{
	// 기를 모으는 동안만 켠다. 찌르는 순간 빠르게 걷어 낸다(천천히 빠지면 무채색 띠가 회색 줄처럼 남았다).
	const bool bFocus = Phase == EUltimatePhase::Charging;
	FocusWeight = DeltaSeconds > 0.f
		? FMath::FInterpTo(FocusWeight, bFocus ? 1.f : 0.f, DeltaSeconds, bFocus ? FocusInterpSpeed : FocusFadeOutSpeed)
		: FocusWeight;
	// 기를 모으는 동안 밝은 띠가 넓은 데서(화면 전체) 칼날 방향의 좁은 띠로 좁아진다 = 외곽부터 어둠이 차오른다
	CurrentBandWidth = Phase == EUltimatePhase::Charging
		? FMath::Lerp(FocusBandStart, FocusBandWidth, FMath::SmoothStep(0.f, 1.f, FMath::Clamp(GetPhaseTime() / ChargeTime, 0.f, 1.f)))
		: FocusBandWidth;
	if (!FocusMID || !Camera)
	{
		return;
	}
	// 블렌더블 가중치는 켜짐(1)/꺼짐(0)만 쓰고, 세기는 머티리얼의 Strength로만 조절한다.
	// 가중치가 0~1 사이면 엔진이 머티리얼 파라미터를 "머티리얼 기본값 ↔ 넣은 값"으로 섞는데, 기본값(좁은 띠, 화면 가운데, 가로 방향)이
	// 섞여 들어가 필살기를 쓴 직후 좁은 비네트가 잠깐 보였다(버그).
	const bool bOn = FocusWeight > 0.001f;
	APlayerController* PC = OwnerPlayer ? Cast<APlayerController>(OwnerPlayer->GetController()) : nullptr;
	int32 SizeX = 0, SizeY = 0;
	if (PC)
	{
		PC->GetViewportSize(SizeX, SizeY);
	}
	FVector2D PlayerScreen, AheadScreen;
	const FVector Center = GetOwner()->GetActorLocation();
	const bool bProjected = bOn && PC && SizeX > 0 && SizeY > 0 && PC->ProjectWorldLocationToScreen(Center, PlayerScreen)
		&& PC->ProjectWorldLocationToScreen(Center + AimDirection * 600.f, AheadScreen);
	// 화면 위치를 못 구한 프레임에는 켜지 않는다(엉뚱한 자리에 띠가 그려지지 않게)
	for (FWeightedBlendable& Blendable : Camera->PostProcessSettings.WeightedBlendables.Array)
	{
		if (Blendable.Object == FocusMID)
		{
			Blendable.Weight = bProjected ? 1.f : 0.f;
		}
	}
	if (!bProjected)
	{
		FocusMID->SetScalarParameterValue(StrengthParam, 0.f);
		return;
	}
	const FVector2D Size(SizeX, SizeY);
	const FVector2D PlayerUV = PlayerScreen / Size;
	const FVector2D DirUV = ((AheadScreen - PlayerScreen) / Size).GetSafeNormal();
	FocusMID->SetVectorParameterValue(PlayerUVParam, FLinearColor(PlayerUV.X, PlayerUV.Y, 0.f, 0.f));
	FocusMID->SetVectorParameterValue(AimDirParam, FLinearColor(DirUV.X, DirUV.Y, 0.f, 0.f));
	FocusMID->SetScalarParameterValue(BandWidthParam, CurrentBandWidth);
	FocusMID->SetScalarParameterValue(StrengthParam, FocusWeight);
	FocusMID->SetScalarParameterValue(AspectParam, static_cast<float>(SizeX) / SizeY);
}

void UUltimateComponent::UpdateMotes()
{
	if (!OwnerPlayer)
	{
		return;
	}
	const bool bShow = Phase == EUltimatePhase::Charging;
	for (UInstancedStaticMeshComponent* Layer : { Motes.Get(), InfallMotes.Get() })
	{
		if (Layer && Layer->IsVisible() != bShow)
		{
			Layer->SetVisibility(bShow);
		}
	}
	VisibleInfall = 0;
	if (!bShow)
	{
		return;
	}

	// 블랙홀 유입: 멀리서 칼날의 한 점으로 가속하며 빨려 들고, 빠를수록 진행 방향으로 길게 늘어난다.
	// 기가 찰수록 더 많은 줄기가 보인다.
	if (InfallMotes)
	{
		const float T = GetPhaseTime();
		const float Progress = FMath::Clamp(T / ChargeTime, 0.f, 1.f);
		const FVector Pivot = OwnerPlayer->GetWeaponPivotLocation();
		const FVector Tip = OwnerPlayer->GetSwordTipLocation();
		const int32 Active = FMath::CeilToInt(InfallCount * (0.25f + 0.75f * Progress));
		for (int32 i = 0; i < InfallCount; ++i)
		{
			if (i >= Active)
			{
				InfallMotes->UpdateInstanceTransform(i, FTransform(FRotator::ZeroRotator, Pivot, FVector::ZeroVector), true, false, true);
				continue;
			}
			++VisibleInfall;
			const float Seed = FMath::Fmod(i * 0.754877f, 1.f);
			const float P = FMath::Fmod(T / InfallCycle + Seed, 1.f);
			const FVector Target = FMath::Lerp(Pivot, Tip, 0.5f + 0.5f * FMath::Fmod(i * 0.4142f, 1.f));
			// 출발 방향: 사방(수평 위주, 위아래 조금)
			const float Yaw = FMath::DegreesToRadians(360.f * FMath::Fmod(i * 0.618034f, 1.f));
			const float Lift = 0.35f * (FMath::Fmod(i * 0.3819f, 1.f) - 0.5f);
			const FVector StartDir = FVector(FMath::Cos(Yaw), FMath::Sin(Yaw), Lift).GetSafeNormal();
			// 가까워질수록 빨라짐(거리 ∝ (1-p)^2), 끝에서 살짝 휘감김
			const float Dist = InfallRadius * (0.7f + 0.3f * Seed) * FMath::Square(1.f - P);
			const FVector Dir = StartDir.RotateAngleAxis(70.f * P * P, FVector::UpVector);
			const FVector Location = Target + Dir * Dist;
			const float Speed = 2.f * (1.f - P);
			const float Size = InfallSize * (1.f - 0.5f * P);
			const FVector Scale(Size * (1.f + (InfallStretch - 1.f) * P) / 100.f, Size / 100.f, Size / 100.f);
			InfallMotes->UpdateInstanceTransform(i, FTransform((-Dir).Rotation(), Location, Speed > 0.f ? Scale : FVector::ZeroVector), true, false, true);
		}
		InfallMotes->MarkRenderStateDirty();
	}
	if (!Motes)
	{
		return;
	}
	// 은하수처럼: 나선 팔 3개를 따라 바깥에서 칼날로 소용돌이치며 빨려 든다. 각 별빛은 MoteCycle마다 다시 바깥에서 시작한다.
	const float T = GetPhaseTime();
	const float FadeIn = FMath::Clamp(T / 0.15f, 0.f, 1.f);
	const FVector Pivot = OwnerPlayer->GetWeaponPivotLocation();
	const FVector Tip = OwnerPlayer->GetSwordTipLocation();
	for (int32 i = 0; i < MoteCount; ++i)
	{
		const float Phase01 = FMath::Fmod(i * 0.618034f, 1.f);
		const float P = FMath::Fmod(T / MoteCycle + Phase01, 1.f);
		const float BladeFrac = 0.35f + 0.65f * FMath::Fmod(i * 0.371f, 1.f);
		const FVector Target = FMath::Lerp(Pivot, Tip, BladeFrac);
		const float Radius = MoteRadius * FMath::Pow(1.f - P, 1.3f) * (0.6f + 0.4f * FMath::Fmod(i * 0.29f, 1.f));
		const float Angle = FMath::DegreesToRadians((i % 3) * 120.f + P * 300.f + i * 5.f);
		const FVector Offset(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.35f * Radius * FMath::Sin(2.f * Angle));
		const float Size = MoteSize * (0.35f + 0.65f * (1.f - P)) * FadeIn;
		Motes->UpdateInstanceTransform(i, FTransform(FRotator(P * 360.f, i * 13.f, 0.f), Target + Offset, FVector(Size / 100.f)), true, false, true);
	}
	Motes->MarkRenderStateDirty();
}
