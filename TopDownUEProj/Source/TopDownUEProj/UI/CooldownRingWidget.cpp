#include "UI/CooldownRingWidget.h"

#include "Character/PlayerCharacter.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName ProgressParam(TEXT("Progress"));
	const FName ColorParam(TEXT("Color"));
	const FName SegmentsParam(TEXT("Segments"));
}

void UCooldownRingWidget::SetPlayer(APlayerCharacter* InPlayer)
{
	Player = InPlayer;
	Refresh(0.f);
}

void UCooldownRingWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (RingImage)
	{
		// 브러시에 지정된 머티리얼로 이 위젯 전용 인스턴스를 만든다. 파라미터를 바꿔도 다른 위젯에 영향이 없다.
		RingMaterial = RingImage->GetDynamicMaterial();
		if (RingMaterial)
		{
			// 쿨타임 표시 색은 MI_MeleeRing에 정한 색을 그대로 쓴다.
			RingMaterial->GetVectorParameterValue(FHashedMaterialParameterInfo(ColorParam), BaseColor);
		}
	}
	Refresh(0.f);
}

void UCooldownRingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Refresh(InDeltaTime);
}

void UCooldownRingWidget::Refresh(float DeltaSeconds)
{
	// 콤보가 생기면서 근접 쿨타임(0.4초)은 링으로 보여 줄 만큼 의미가 없어졌다. 대신 두 가지를 보여 준다.
	//  1) 꾹 누르는 동안: 차징 진행도 (한 원, 다 차면 강조 색)
	//  2) 콤보 1·2타 뒤: 3칸 중 지금까지 친 칸 수. 콤보가 끊길 때까지 남은 시간만큼 서서히 흐려진다.
	//     "지금 한 번 더 누르면 3타(회전 베기)"를 눈으로 알 수 있게 한다.
	const APlayerCharacter* P = Player.Get();
	const bool bCharging = P && P->IsChargingMelee();
	const int32 ComboStep = P ? P->GetComboIndex() : 0;
	const float ComboWindow = P ? P->GetComboWindowRatio() : 0.f;

	float Segments = 0.f;
	float Opacity = 1.f;
	FLinearColor Color = BaseColor;
	if (bCharging)
	{
		DisplayedProgress = P->GetMeleeChargeRatio();
		Color = DisplayedProgress >= 1.f ? ChargeFullColor : ChargeColor;
		bShown = true;
	}
	else if (ComboStep > 0 && ComboWindow > 0.f)
	{
		Segments = static_cast<float>(ComboSegments);
		DisplayedProgress = static_cast<float>(ComboStep) / ComboSegments;
		Opacity = FMath::Lerp(ComboMinOpacity, 1.f, ComboWindow);
		bShown = true;
	}
	else
	{
		bShown = false;
	}

	if (RingMaterial)
	{
		RingMaterial->SetScalarParameterValue(ProgressParam, DisplayedProgress);
		RingMaterial->SetScalarParameterValue(SegmentsParam, Segments);
		RingMaterial->SetVectorParameterValue(ColorParam, Color);
	}
	// 위젯 자신이 아니라 이미지만 숨긴다. 자기 자신을 Collapsed로 만들면 Slate가 NativeTick을 더 부르지 않아서
	// 한 번 숨은 뒤로는 다시 나타나지 못한다(실제로 있었던 버그).
	if (RingImage)
	{
		RingImage->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		RingImage->SetRenderOpacity(Opacity);
	}
}