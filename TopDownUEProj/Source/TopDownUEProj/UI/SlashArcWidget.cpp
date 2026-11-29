#include "UI/SlashArcWidget.h"

#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName ProgressParam(TEXT("Progress"));
	const FName StartParam(TEXT("Start"));
	const FName ColorParam(TEXT("Color"));
}

void USlashArcWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ArcMaterial = ArcImage ? ArcImage->GetDynamicMaterial() : nullptr;
	SetArcVisible(false);
}

void USlashArcWidget::Play(float StartFrac, float Sweep, bool bReverse, float InSweepTime, const FLinearColor& Color)
{
	PlayStart = StartFrac;
	PlaySweep = FMath::Clamp(Sweep, 0.f, 1.f);
	bPlayReverse = bReverse;
	PlaySweepTime = FMath::Max(0.01f, InSweepTime);
	Age = 0.f;
	bPlaying = true;
	if (ArcMaterial)
	{
		ArcMaterial->SetVectorParameterValue(ColorParam, Color);
	}
	SetArcVisible(true);
	Apply();
}

void USlashArcWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bPlaying)
	{
		return;
	}
	Age += InDeltaTime;
	if (Age >= PlaySweepTime + FadeTime)
	{
		bPlaying = false;
		SetArcVisible(false);
		return;
	}
	Apply();
}

void USlashArcWidget::Apply()
{
	const float Filled = PlaySweep * FMath::Clamp(Age / PlaySweepTime, 0.f, 1.f);
	if (ArcMaterial)
	{
		// 역방향은 끝(Start + Sweep)을 고정하고 시작점을 거꾸로 당긴다. 머티리얼이 frac으로 감싸므로 음수여도 된다.
		const float Start = bPlayReverse ? PlayStart + PlaySweep - Filled : PlayStart;
		ArcMaterial->SetScalarParameterValue(StartParam, Start);
		ArcMaterial->SetScalarParameterValue(ProgressParam, Filled);
	}
	if (ArcImage)
	{
		ArcImage->SetRenderOpacity(Age <= PlaySweepTime ? 1.f : FMath::Clamp(1.f - (Age - PlaySweepTime) / FadeTime, 0.f, 1.f));
	}
}

void USlashArcWidget::SetArcVisible(bool bVisible)
{
	// 위젯 자신을 Collapsed로 만들면 NativeTick이 멈추므로 이미지만 숨긴다 (CooldownRingWidget과 같은 이유)
	if (ArcImage)
	{
		ArcImage->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
