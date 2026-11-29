#include "Combat/AreaIndicator.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName OriginParam(TEXT("Origin"));
	const FName DirParam(TEXT("Dir"));
	const FName RadiusParam(TEXT("Radius"));
	const FName LengthParam(TEXT("Length"));
	const FName HalfWidthParam(TEXT("HalfWidth"));
	const FName ShapeParam(TEXT("Shape"));
	const FName ProgressParam(TEXT("Progress"));
	const FName OpacityParam(TEXT("Opacity"));
	const FName ColorParam(TEXT("Color"));

	// 바닥과 겹쳐 깜빡이지 않도록 살짝 띄운다
	constexpr float GroundOffset = 4.f;
	// 섬광이 사라진 뒤 액터가 남아 있는 여유 시간
	constexpr float FlashLinger = 0.05f;
}

AAreaIndicator::AAreaIndicator()
{
	PrimaryActorTick.bCanEverTick = true;

	Plane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plane"));
	RootComponent = Plane;
	Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plane->SetCastShadow(false);
	Plane->SetCanEverAffectNavigation(false);
}

AAreaIndicator* AAreaIndicator::Spawn(UWorld* World, TSubclassOf<AAreaIndicator> Class)
{
	if (!World || !Class)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AAreaIndicator>(Class, FTransform::Identity, Params);
}

void AAreaIndicator::ShowCircle(const FVector& Center, float GroundZ, float Radius, float InDuration, EAreaIndicatorMode InMode, const FLinearColor& Color)
{
	Shape = EAreaShape::Circle;
	const FVector Location(Center.X, Center.Y, GroundZ + GroundOffset);
	// 기본 평면은 100 x 100이다. 원이 다 들어가도록 지름만큼 키운다.
	SetActorTransform(FTransform(FRotator::ZeroRotator, Location, FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, 1.f)));

	Material = Plane->CreateDynamicMaterialInstance(0);
	if (Material)
	{
		Material->SetScalarParameterValue(ShapeParam, 0.f);
		Material->SetVectorParameterValue(OriginParam, FLinearColor(Location.X, Location.Y, Location.Z, 0.f));
		Material->SetVectorParameterValue(DirParam, FLinearColor(1.f, 0.f, 0.f, 0.f));
		Material->SetScalarParameterValue(RadiusParam, Radius);
	}
	Begin(InDuration, InMode, Color);
}

void AAreaIndicator::ShowRect(const FVector& Start, const FVector& Direction, float GroundZ, float Length, float HalfWidth, float InDuration,
	EAreaIndicatorMode InMode, const FLinearColor& Color)
{
	Shape = EAreaShape::Rect;
	const FVector Dir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();
	const FVector Origin(Start.X, Start.Y, GroundZ + GroundOffset);
	// 평면을 직사각형 가운데에 두고 진행 방향으로 돌려 길이 x 폭으로 늘린다.
	const FVector Center = Origin + Dir * (Length * 0.5f);
	SetActorTransform(FTransform(FRotator(0.f, Dir.Rotation().Yaw, 0.f), Center,
		FVector(FMath::Max(Length, 1.f) / 100.f, HalfWidth * 2.f / 100.f, 1.f)));

	Material = Plane->CreateDynamicMaterialInstance(0);
	if (Material)
	{
		Material->SetScalarParameterValue(ShapeParam, 1.f);
		Material->SetVectorParameterValue(OriginParam, FLinearColor(Origin.X, Origin.Y, Origin.Z, 0.f));
		Material->SetVectorParameterValue(DirParam, FLinearColor(Dir.X, Dir.Y, 0.f, 0.f));
		Material->SetScalarParameterValue(LengthParam, Length);
		Material->SetScalarParameterValue(HalfWidthParam, HalfWidth);
	}
	Begin(InDuration, InMode, Color);
}

void AAreaIndicator::ShowRectBand(const FVector& Start, const FVector& Direction, float GroundZ, float Length, float HalfWidth,
	float Thickness, float InDuration, EAreaIndicatorMode InMode, const FLinearColor& Color, float FrontThickness)
{
	Shape = EAreaShape::RectBand;
	const FVector Dir = Direction.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : Direction.GetSafeNormal2D();
	const FVector Origin(Start.X, Start.Y, GroundZ + GroundOffset);
	// 평면은 ShowRect와 같이 직사각형 가운데에 둔다. 안쪽을 비우는 것은 머티리얼이 한다.
	SetActorTransform(FTransform(FRotator(0.f, Dir.Rotation().Yaw, 0.f), Origin + Dir * (Length * 0.5f),
		FVector(FMath::Max(Length, 1.f) / 100.f, FMath::Max(HalfWidth, 1.f) * 2.f / 100.f, 1.f)));

	Material = Plane->CreateDynamicMaterialInstance(0);
	if (Material)
	{
		// 머티리얼의 Shape 2: Origin = 시작(뒤 변), Length = 길이, HalfWidth = 반폭, Radius = 옆 띠 두께,
		// Dir.z = 앞 띠 두께 (Dir는 xy만 방향으로 쓰므로 z 칸을 빌린다. 새 파라미터를 늘리지 않으려고)
		const float Front = FrontThickness > 0.f ? FrontThickness : Thickness;
		Material->SetScalarParameterValue(ShapeParam, 2.f);
		Material->SetVectorParameterValue(OriginParam, FLinearColor(Origin.X, Origin.Y, Origin.Z, 0.f));
		Material->SetVectorParameterValue(DirParam, FLinearColor(Dir.X, Dir.Y, FMath::Max(Front, 1.f), 0.f));
		Material->SetScalarParameterValue(LengthParam, Length);
		Material->SetScalarParameterValue(HalfWidthParam, HalfWidth);
		Material->SetScalarParameterValue(RadiusParam, FMath::Max(Thickness, 1.f));
	}
	Begin(InDuration, InMode, Color);
}

void AAreaIndicator::Begin(float InDuration, EAreaIndicatorMode InMode, const FLinearColor& Color)
{
	Mode = InMode;
	Duration = FMath::Max(0.01f, InDuration);
	Age = 0.f;
	if (Material)
	{
		Material->SetVectorParameterValue(ColorParam, Color);
	}
	ApplyAnimation();
	// 예고는 다 차면 공격 쪽에서 지우지만, 혹시 남더라도 사라지게 수명을 건다.
	SetLifeSpan(Duration + FlashLinger);
}

float AAreaIndicator::GetProgress() const
{
	return FMath::Clamp(Age / Duration, 0.f, 1.f);
}

void AAreaIndicator::Dismiss()
{
	Destroy();
}

void AAreaIndicator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	ApplyAnimation();
}

void AAreaIndicator::ApplyAnimation()
{
	if (!Material)
	{
		return;
	}
	const float T = GetProgress();
	if (Mode == EAreaIndicatorMode::Telegraph)
	{
		// 윤곽은 처음부터 보이고, 안쪽이 시간에 맞춰 차오른다. 다 차는 순간이 공격 순간이다.
		Material->SetScalarParameterValue(ProgressParam, T);
		Material->SetScalarParameterValue(OpacityParam, FMath::Min(1.f, T * 6.f));
	}
	else
	{
		// 섬광: 꽉 찬 상태로 시작해서 빠르게 사라진다
		Material->SetScalarParameterValue(ProgressParam, 1.f);
		Material->SetScalarParameterValue(OpacityParam, FMath::Square(1.f - T));
	}
}
