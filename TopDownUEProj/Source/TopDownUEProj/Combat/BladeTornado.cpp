#include "Combat/BladeTornado.h"

#include "Combat/HealthComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName TornadoCenterParam(TEXT("Center"));
	const FName TornadoRadiusParam(TEXT("Radius"));
	const FName TornadoOpacityParam(TEXT("Opacity"));

	// 인덱스마다 고정된 0~1 난수 (매 프레임 같은 값이 나와야 줄기가 튀지 않는다)
	float Hash01(int32 Index, int32 Salt)
	{
		const float X = FMath::Sin(static_cast<float>(Index) * 12.9898f + static_cast<float>(Salt) * 78.233f) * 43758.5453f;
		return X - FMath::FloorToFloat(X);
	}

	// 0~1 구간 양 끝에서 부드럽게 0으로 (바닥에서 돋아나고 꼭대기에서 사라지게)
	float EdgeFade(float H, float In, float Out)
	{
		return FMath::Clamp(H / In, 0.f, 1.f) * FMath::Clamp((1.f - H) / Out, 0.f, 1.f);
	}

	void SetupVisual(UPrimitiveComponent* Component)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCastShadow(false);
		Component->SetCanEverAffectNavigation(false);
	}

	UInstancedStaticMeshComponent* MakeLayer(AActor* Owner, USceneComponent* Root, const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Layer = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Layer->SetupAttachment(Root);
		SetupVisual(Layer);
		Layer->SetUsingAbsoluteLocation(true);
		Layer->SetUsingAbsoluteRotation(true);
		Layer->SetUsingAbsoluteScale(true);
		return Layer;
	}

	void FillInstances(UInstancedStaticMeshComponent* Layer, int32 Count, const FVector& At)
	{
		Layer->ClearInstances();
		TArray<FTransform> Instances;
		Instances.Init(FTransform(FRotator::ZeroRotator, At, FVector::ZeroVector), Count);
		Layer->AddInstances(Instances, false);
	}
}

ABladeTornado::ABladeTornado()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Blades = MakeLayer(this, Root, TEXT("Blades"));
	Funnel = MakeLayer(this, Root, TEXT("Funnel"));
	DebrisRock = MakeLayer(this, Root, TEXT("DebrisRock"));
	DebrisSoil = MakeLayer(this, Root, TEXT("DebrisSoil"));

	Scar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Scar"));
	Scar->SetupAttachment(Root);
	SetupVisual(Scar);
	Scar->SetUsingAbsoluteLocation(true);
	Scar->SetUsingAbsoluteRotation(true);
	Scar->SetUsingAbsoluteScale(true);
}

void ABladeTornado::Init(AActor* InDamageCauser, AController* InInstigator, const FVector& Center, float GroundZ, float InRadius, float InTotalDamage)
{
	DamageCauser = InDamageCauser;
	InstigatorController = InInstigator;
	CenterLocation = FVector(Center.X, Center.Y, GroundZ);
	FloorZ = GroundZ;
	Radius = FMath::Max(InRadius, 10.f);
	TotalDamage = FMath::Max(InTotalDamage, 0.f);
	SetActorLocation(CenterLocation);

	FillInstances(Blades, BladeCount, CenterLocation);
	FillInstances(Funnel, FunnelStreakCount, CenterLocation);
	FillInstances(DebrisRock, DebrisPerMaterial, CenterLocation);
	FillInstances(DebrisSoil, DebrisPerMaterial, CenterLocation);

	// 바닥 자국: 판정 원보다 조금 넓게 (바깥으로 튄 칼자국까지)
	const float ScarSize = Radius * 2.f * 1.15f;
	Scar->SetWorldLocationAndRotation(FVector(CenterLocation.X, CenterLocation.Y, FloorZ + 2.5f), FRotator::ZeroRotator);
	Scar->SetWorldScale3D(FVector(ScarSize / 100.f, ScarSize / 100.f, 1.f));
	ScarMaterial = Scar->CreateDynamicMaterialInstance(0);
	if (ScarMaterial)
	{
		ScarMaterial->SetVectorParameterValue(TornadoCenterParam, FLinearColor(CenterLocation.X, CenterLocation.Y, FloorZ, 0.f));
		ScarMaterial->SetScalarParameterValue(TornadoRadiusParam, Radius);
	}

	// 회전 베기가 한 바퀴 돈 뒤에 솟구친다 (StartDelay 동안은 아무것도 보이지 않고 판정도 없다)
	Age = -StartDelay;
	bSoundPlayed = false;
	TicksDone = 0;
	TicksWithHit = 0;
	Advance(0.f);
	SetLifeSpan(StartDelay + FMath::Max(ScarLifetime, Duration + DissipateTime + DebrisRiseTime) + 0.1f);
}

void ABladeTornado::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void ABladeTornado::Advance(float DeltaSeconds)
{
	Age += DeltaSeconds;
	if (!bSoundPlayed && Age >= 0.f)
	{
		bSoundPlayed = true;
		if (TornadoSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, TornadoSound, CenterLocation);
		}
	}
	// 0.5초 안에 5틱: 0, 0.1, 0.2, 0.3, 0.4초
	const float Interval = Duration / TickCount;
	while (TicksDone < TickCount && Age >= Interval * TicksDone)
	{
		ApplyTick();
		++TicksDone;
	}
	UpdateVisuals();
}

void ABladeTornado::ApplyTick()
{
	UWorld* World = GetWorld();
	if (!World || TotalDamage <= 0.f)
	{
		return;
	}
	AActor* Causer = DamageCauser.Get();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BladeTornado), false, Causer);
	World->OverlapMultiByObjectType(Overlaps, CenterLocation, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Radius + 300.f), Params);

	TSet<AActor*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Target == Causer || Hit.Contains(Target))
		{
			continue;
		}
		const UHealthComponent* Health = Target->FindComponentByClass<UHealthComponent>();
		if (!Health || Health->IsDead())
		{
			continue;
		}
		const FVector Offset = (Target->GetActorLocation() - CenterLocation) * FVector(1.f, 1.f, 0.f);
		if (Offset.Size() > Radius + Target->GetSimpleCollisionRadius())
		{
			continue;
		}
		Hit.Add(Target);
		// 상승 기류: 바깥으로 밀어내지 않고 가운데로 살짝 끌어당긴다 (5틱 동안 원 밖으로 튕겨 나가지 않게)
		const FVector Direction = Offset.IsNearlyZero() ? FVector::ForwardVector : -Offset.GetSafeNormal2D();
		const FHitResult HitResult(Target, Overlap.GetComponent(), Target->GetActorLocation(), -Direction);
		UGameplayStatics::ApplyPointDamage(Target, TotalDamage / TickCount, Direction, HitResult, InstigatorController.Get(), Causer, DamageType);
	}
	if (Hit.Num() > 0)
	{
		++TicksWithHit;
		if (TickHitSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, TickHitSound, CenterLocation);
		}
	}
}

void ABladeTornado::UpdateVisuals()
{
	// 전체 세기: 솟구치며 커지고(GrowTime), 판정이 끝나면 흩어진다(DissipateTime)
	const float Grow = 1.f - FMath::Square(1.f - FMath::Clamp(Age / GrowTime, 0.f, 1.f));
	const float Fade = 1.f - FMath::Clamp((Age - Duration) / DissipateTime, 0.f, 1.f);
	const float Strength = Grow * Fade;
	const float BottomR = Radius * BottomRadiusRatio;
	const float TopR = Radius * TopRadiusRatio;
	const float CurrentHeight = Height * Grow;

	// 칼날: 나선으로 돌며 바닥에서 꼭대기로 솟구친다. 진행 방향(접선)으로 눕히고 위로 살짝 들어 올린다.
	VisibleBlades = 0;
	for (int32 i = 0; i < BladeCount; ++i)
	{
		const float H = FMath::Frac(Hash01(i, 1) + Age / BladeRiseTime);
		const float R = FMath::Lerp(BottomR, TopR, H) * (0.85f + 0.3f * Hash01(i, 2));
		const float Angle = 2.f * PI * (Hash01(i, 3) + Age * SpinRevsPerSecond * (1.f - SpinFalloff * H));
		const FVector Pos = CenterLocation + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 30.f + H * CurrentHeight);
		const float Scale = Strength * EdgeFade(H, 0.08f, 0.15f);
		const FRotator Rot(20.f + 25.f * Hash01(i, 4), FMath::RadiansToDegrees(Angle) + 90.f, 360.f * Hash01(i, 5));
		Blades->UpdateInstanceTransform(i, FTransform(Rot, Pos, BladeSize / 100.f * Scale), true, false, true);
		VisibleBlades += Scale > 0.05f ? 1 : 0;
	}

	// 바람 줄기: 칼날보다 안쪽에서 더 빠르게 도는 회색·흰 줄기 (전형적인 용오름 깔때기)
	for (int32 i = 0; i < FunnelStreakCount; ++i)
	{
		const float H = FMath::Frac(Hash01(i, 11) + Age / StreakRiseTime);
		const float R = FMath::Lerp(BottomR * 0.7f, TopR * 0.95f, FMath::Pow(H, 0.8f)) * (0.8f + 0.4f * Hash01(i, 12));
		const float Angle = 2.f * PI * (Hash01(i, 13) + Age * SpinRevsPerSecond * 1.4f * (1.f - SpinFalloff * H));
		const FVector Pos = CenterLocation + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, 10.f + H * CurrentHeight);
		const float Scale = Strength * EdgeFade(H, 0.1f, 0.25f);
		const FVector Size(StreakSize.X * (0.6f + 0.8f * H), StreakSize.Y, StreakSize.Z);
		const FRotator Rot(10.f + 8.f * Hash01(i, 14), FMath::RadiansToDegrees(Angle) + 90.f, 0.f);
		Funnel->UpdateInstanceTransform(i, FTransform(Rot, Pos, Size / 100.f * Scale), true, false, true);
	}

	// 잔해: 바닥(원 안 여기저기)에서 뜯겨 나와 돌면서 가운데로 빨려 들며 위로 솟는다
	VisibleDebris = 0;
	int32 Salt = 0;
	for (UInstancedStaticMeshComponent* Layer : { DebrisRock.Get(), DebrisSoil.Get() })
	{
		Salt += 100;
		for (int32 i = 0; i < DebrisPerMaterial; ++i)
		{
			const float Delay = 0.3f * Hash01(i, Salt + 1);
			const float T = (Age - Delay) / DebrisRiseTime;
			const bool bAlive = T >= 0.f && T < 1.f;
			const float Tc = FMath::Clamp(T, 0.f, 1.f);
			const float StartR = Radius * (0.35f + 0.65f * Hash01(i, Salt + 2));
			const float R = FMath::Lerp(StartR, FMath::Lerp(BottomR, TopR, Tc * 0.8f), FMath::SmoothStep(0.f, 1.f, Tc));
			const float Angle = 2.f * PI * (Hash01(i, Salt + 3) + Tc * 1.4f);
			const FVector Pos = CenterLocation + FVector(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R,
				15.f + FMath::Pow(Tc, 0.75f) * Height * 0.85f);
			const float Size = FMath::Lerp(DebrisMinSize, DebrisMaxSize, FMath::Square(Hash01(i, Salt + 4)))
				* (bAlive ? FMath::Clamp((1.f - Tc) / 0.2f, 0.f, 1.f) * FMath::Clamp(Tc / 0.05f, 0.f, 1.f) : 0.f);
			const FRotator Tumble(Age * 600.f * Hash01(i, Salt + 5), Age * 480.f, Age * 720.f * Hash01(i, Salt + 6));
			Layer->UpdateInstanceTransform(i, FTransform(Tumble, Pos, FVector(Size / 100.f)), true, false, true);
			VisibleDebris += Size > 0.5f ? 1 : 0;
		}
	}

	for (UInstancedStaticMeshComponent* Layer : { Blades.Get(), Funnel.Get(), DebrisRock.Get(), DebrisSoil.Get() })
	{
		Layer->MarkRenderStateDirty();
	}

	// 바닥 자국: 순식간에 패이고(0.1초), 머물렀다가 흐려진다
	const float In = FMath::Clamp(Age / 0.1f, 0.f, 1.f);
	const float Out = 1.f - FMath::Clamp((Age - (ScarLifetime - ScarFadeTime)) / ScarFadeTime, 0.f, 1.f);
	ScarOpacity = In * Out;
	if (ScarMaterial)
	{
		ScarMaterial->SetScalarParameterValue(TornadoOpacityParam, ScarOpacity);
	}
}
