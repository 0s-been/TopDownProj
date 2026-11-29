#include "Game/GroundDecorator.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"

namespace
{
	UInstancedStaticMeshComponent* MakeLayer(AActor* Owner, USceneComponent* Root, const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Layer = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Layer->SetupAttachment(Root);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCastShadow(false);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetGenerateOverlapEvents(false);
		// 멀리 있는 잎은 안 그려도 티가 나지 않는다. 탑다운 카메라 거리(약 1400~2000cm)보다 넉넉하게.
		Layer->SetCullDistances(0, 6000);
		return Layer;
	}

	// 기본 큐브(100cm)를 기준으로 한 크기(cm) → 스케일
	FVector CubeScale(float X, float Y, float Z)
	{
		return FVector(X, Y, Z) / 100.f;
	}
}

AGroundDecorator::AGroundDecorator()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	GrassDark = MakeLayer(this, Root, TEXT("GrassDark"));
	GrassLight = MakeLayer(this, Root, TEXT("GrassLight"));
	FlowerWhite = MakeLayer(this, Root, TEXT("FlowerWhite"));
	FlowerYellow = MakeLayer(this, Root, TEXT("FlowerYellow"));
	FlowerPurple = MakeLayer(this, Root, TEXT("FlowerPurple"));

	HedgeDark = MakeLayer(this, Root, TEXT("HedgeDark"));
	HedgeLight = MakeLayer(this, Root, TEXT("HedgeLight"));
	Trees = MakeLayer(this, Root, TEXT("Trees"));
	// 울타리와 나무는 크고 수가 적어서 그림자를 켠다. 바닥에 드리운 그림자가 "높이가 있는 숲"으로 보이게 한다.
	for (UInstancedStaticMeshComponent* Layer : { HedgeDark.Get(), HedgeLight.Get(), Trees.Get() })
	{
		Layer->SetCastShadow(true);
		Layer->SetCullDistances(0, 9000);
	}

	OuterGround = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OuterGround"));
	OuterGround->SetupAttachment(Root);
	OuterGround->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OuterGround->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	OuterGround->SetCastShadow(false);
	OuterGround->SetCanEverAffectNavigation(false);
	OuterGround->SetGenerateOverlapEvents(false);
}

void AGroundDecorator::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Regenerate();
}

void AGroundDecorator::Regenerate()
{
	for (UInstancedStaticMeshComponent* Layer : { GrassDark.Get(), GrassLight.Get(), FlowerWhite.Get(), FlowerYellow.Get(), FlowerPurple.Get(),
		HedgeDark.Get(), HedgeLight.Get(), Trees.Get() })
	{
		Layer->ClearInstances();
	}

	// 고정 시드: 에디터와 게임에서 같은 배치
	FRandomStream Rng(Seed);
	TArray<FTransform> Dark, Light, White, Yellow, Purple;

	// 1) 아레나 안
	AddGrassAndFlowers(Rng, [&]()
	{
		return FVector(Rng.FRandRange(-HalfExtent.X, HalfExtent.X), Rng.FRandRange(-HalfExtent.Y, HalfExtent.Y), GroundOffset);
	}, GrassClumps, FlowerPatches, Dark, Light, White, Yellow, Purple);

	// 2) 벽 너머: 벽선 바깥 ~ OuterExtent 사이에도 같은 잔디와 꽃 (바닥이 계속 이어지는 것처럼)
	AddGrassAndFlowers(Rng, [&]()
	{
		for (int32 Try = 0; Try < 50; ++Try)
		{
			const FVector P(Rng.FRandRange(-OuterExtent.X, OuterExtent.X), Rng.FRandRange(-OuterExtent.Y, OuterExtent.Y), GroundOffset);
			if (IsOutsideWalls(FVector2D(P.X, P.Y)))
			{
				return P;
			}
		}
		return FVector(OuterExtent.X, OuterExtent.Y, GroundOffset);
	}, OuterGrassClumps, OuterFlowerPatches, Dark, Light, White, Yellow, Purple);

	GrassDark->AddInstances(Dark, false);
	GrassLight->AddInstances(Light, false);
	FlowerWhite->AddInstances(White, false);
	FlowerYellow->AddInstances(Yellow, false);
	FlowerPurple->AddInstances(Purple, false);

	// 3) 벽선의 덤불 울타리와 그 바깥의 고목
	BuildHedge(Rng);
	BuildTrees(Rng);

	// 4) 벽 너머 바닥: 기본 평면(100cm)을 바깥 범위보다 조금 크게, 아레나 바닥보다 2.5cm 아래에 (겹치는 곳은 아레나 바닥이 보인다)
	OuterGround->SetRelativeLocation(FVector(0.f, 0.f, GroundOffset - 2.5f));
	OuterGround->SetRelativeScale3D(FVector((OuterExtent.X * 2.f + 1000.f) / 100.f, (OuterExtent.Y * 2.f + 1000.f) / 100.f, 1.f));
}

bool AGroundDecorator::IsOutsideWalls(const FVector2D& LocalPoint) const
{
	// 벽 바깥 면(벽선 + 반 두께 50)보다 바깥
	return FMath::Abs(LocalPoint.X) > WallExtent.X + 50.f || FMath::Abs(LocalPoint.Y) > WallExtent.Y + 50.f;
}

void AGroundDecorator::AddGrassAndFlowers(FRandomStream& Rng, TFunctionRef<FVector()> RandomPoint, int32 Clumps, int32 Patches,
	TArray<FTransform>& Dark, TArray<FTransform>& Light, TArray<FTransform>& White, TArray<FTransform>& Yellow, TArray<FTransform>& Purple)
{
	for (int32 i = 0; i < Clumps; ++i)
	{
		const FVector Center = RandomPoint();
		const int32 Blades = Rng.RandRange(3, 5);
		for (int32 b = 0; b < Blades; ++b)
		{
			// 잎: 폭 4cm 정사각 기둥, 높이 10~26cm. 바닥에 서도록 높이의 절반만큼 올린다.
			const float Height = Rng.FRandRange(10.f, 26.f);
			const FVector Offset(Rng.FRandRange(-14.f, 14.f), Rng.FRandRange(-14.f, 14.f), Height * 0.5f);
			// 살짝 기울여 바람에 누운 느낌
			const FRotator Tilt(Rng.FRandRange(-12.f, 12.f), Rng.FRandRange(0.f, 90.f), Rng.FRandRange(-12.f, 12.f));
			const FTransform Blade(Tilt, Center + Offset, CubeScale(4.f, 4.f, Height));
			(Rng.FRand() < 0.55f ? Dark : Light).Add(Blade);
		}
	}

	for (int32 i = 0; i < Patches; ++i)
	{
		const FVector Center = RandomPoint();
		const float Pick = Rng.FRand();
		TArray<FTransform>& Target = Pick < 0.4f ? White : (Pick < 0.75f ? Yellow : Purple);
		const int32 Count = Rng.RandRange(2, 4);
		for (int32 f = 0; f < Count; ++f)
		{
			// 꽃: 줄기(진한 잎과 같은 층) 위에 6cm 꽃송이
			const float StemHeight = Rng.FRandRange(14.f, 24.f);
			const FVector Base = Center + FVector(Rng.FRandRange(-24.f, 24.f), Rng.FRandRange(-24.f, 24.f), 0.f);
			Dark.Add(FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, StemHeight * 0.5f), CubeScale(2.5f, 2.5f, StemHeight)));
			Target.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 90.f), 0.f), Base + FVector(0, 0, StemHeight + 3.f), CubeScale(7.f, 7.f, 5.f)));
		}
	}
}

void AGroundDecorator::BuildHedge(FRandomStream& Rng)
{
	// 네 변을 따라 복셀 덤불 블록을 3줄로 세운다. 안쪽 줄은 낮고 좁게, 바깥 줄은 높게 해서 숲 가장자리처럼 층이 지게 한다.
	// 각 변은 모서리를 덮도록 조금 더 길게 놓는다.
	struct FRow { float Offset; float MinSize; float MaxSize; float MinHeight; float MaxHeight; };
	const FRow Rows[] = { { 25.f, 80.f, 100.f, 100.f, 160.f }, { 115.f, 100.f, 140.f, 160.f, 250.f }, { 215.f, 100.f, 150.f, 130.f, 220.f } };
	constexpr float Step = 85.f;
	constexpr float CornerExtra = 260.f;

	TArray<FTransform> Dark, Light;
	for (int32 Side = 0; Side < 4; ++Side)
	{
		// Side 0/1: X = ±WallExtent.X (Y를 따라), Side 2/3: Y = ±WallExtent.Y (X를 따라)
		const bool bAlongY = Side < 2;
		const float Sign = (Side % 2 == 0) ? 1.f : -1.f;
		const float Line = bAlongY ? WallExtent.X : WallExtent.Y;
		const float Half = (bAlongY ? WallExtent.Y : WallExtent.X) + CornerExtra;
		for (float Along = -Half; Along <= Half; Along += Step)
		{
			for (const FRow& Row : Rows)
			{
				const float Size = Rng.FRandRange(Row.MinSize, Row.MaxSize);
				const float Height = Rng.FRandRange(Row.MinHeight, Row.MaxHeight);
				const float Across = Sign * (Line + Row.Offset + Rng.FRandRange(-12.f, 12.f));
				const float AlongJitter = Along + Rng.FRandRange(-20.f, 20.f);
				const FVector Pos = bAlongY ? FVector(Across, AlongJitter, GroundOffset + Height * 0.5f)
					: FVector(AlongJitter, Across, GroundOffset + Height * 0.5f);
				const FRotator Yaw(0.f, Rng.FRandRange(-10.f, 10.f), 0.f);
				(Rng.FRand() < 0.7f ? Dark : Light).Add(FTransform(Yaw, Pos, CubeScale(Size, Size, Height)));
				// 꼭대기의 작은 밝은 잎 뭉치: 햇빛 받은 윗면처럼 보여 덩어리감이 생긴다
				if (Rng.FRand() < 0.45f)
				{
					const float Tuft = Rng.FRandRange(30.f, 55.f);
					const FVector TuftPos = Pos + FVector(Rng.FRandRange(-25.f, 25.f), Rng.FRandRange(-25.f, 25.f), Height * 0.5f + Tuft * 0.3f);
					Light.Add(FTransform(Yaw, TuftPos, CubeScale(Tuft, Tuft, Tuft * 0.6f)));
				}
			}
		}
	}
	HedgeDark->AddInstances(Dark, false);
	HedgeLight->AddInstances(Light, false);
}

void AGroundDecorator::BuildTrees(FRandomStream& Rng)
{
	// 벽선에서 TreeWallMargin 이상 떨어진 바깥에, 서로 TreeSpacing 이상 떨어지게 고목을 심는다.
	TArray<FVector2D> Placed;
	TArray<FTransform> Instances;
	const int32 MaxTries = TreeCount * 40;
	for (int32 Try = 0; Try < MaxTries && Placed.Num() < TreeCount; ++Try)
	{
		const FVector2D P(Rng.FRandRange(-OuterExtent.X, OuterExtent.X), Rng.FRandRange(-OuterExtent.Y, OuterExtent.Y));
		if (FMath::Abs(P.X) < WallExtent.X + TreeWallMargin && FMath::Abs(P.Y) < WallExtent.Y + TreeWallMargin)
		{
			continue;
		}
		bool bTooClose = false;
		for (const FVector2D& Other : Placed)
		{
			if (FVector2D::DistSquared(P, Other) < FMath::Square(TreeSpacing))
			{
				bTooClose = true;
				break;
			}
		}
		if (bTooClose)
		{
			continue;
		}
		Placed.Add(P);
		const float Scale = Rng.FRandRange(0.85f, 1.45f);
		Instances.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(P.X, P.Y, GroundOffset), FVector(Scale)));
	}
	Trees->AddInstances(Instances, false);
}

int32 AGroundDecorator::GetHedgeInstanceCount() const
{
	return HedgeDark->GetInstanceCount() + HedgeLight->GetInstanceCount();
}

int32 AGroundDecorator::GetTreeInstanceCount() const
{
	return Trees->GetInstanceCount();
}

int32 AGroundDecorator::GetGrassInstanceCount() const
{
	return GrassDark->GetInstanceCount() + GrassLight->GetInstanceCount();
}

int32 AGroundDecorator::GetFlowerInstanceCount() const
{
	return FlowerWhite->GetInstanceCount() + FlowerYellow->GetInstanceCount() + FlowerPurple->GetInstanceCount();
}
