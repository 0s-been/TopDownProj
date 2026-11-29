#include "UI/DamageNumberWidget.h"

#include "Components/TextBlock.h"

void UDamageNumberWidget::Show(float InAmount, const FLinearColor& Color)
{
	Amount = InAmount;
	Age = 0.f;
	if (NumberText)
	{
		NumberText->SetColorAndOpacity(FSlateColor(Color));
	}
	ApplyVisual();
}

void UDamageNumberWidget::AddAmount(float InAmount)
{
	Amount += InAmount;
	// 더해질 때마다 다시 튀어나오게 해서 "여러 발이 한꺼번에 박혔다"는 느낌을 준다.
	Age = 0.f;
	ApplyVisual();
}

float UDamageNumberWidget::ScaleAt(float InAge)
{
	if (InAge < PopUpTime)
	{
		// 0.5배에서 PopScale배로 빠르게 커진다 (EaseOut: 처음에 확 커지고 끝에서 느려진다)
		const float T = InAge / PopUpTime;
		return FMath::Lerp(0.5f, PopScale, 1.f - FMath::Square(1.f - T));
	}
	if (InAge < PopSettleTime)
	{
		// PopScale배에서 1배로 돌아온다
		const float T = (InAge - PopUpTime) / (PopSettleTime - PopUpTime);
		return FMath::Lerp(PopScale, 1.f, T);
	}
	return 1.f;
}

float UDamageNumberWidget::OpacityAt(float InAge)
{
	if (InAge <= FadeStart)
	{
		return 1.f;
	}
	return FMath::Clamp(1.f - (InAge - FadeStart) / (Lifetime - FadeStart), 0.f, 1.f);
}

void UDamageNumberWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Age += InDeltaTime;
	ApplyVisual();
}

void UDamageNumberWidget::ApplyVisual()
{
	if (NumberText)
	{
		NumberText->SetText(FText::AsNumber(FMath::RoundToInt(Amount)));
	}

	const float Scale = ScaleAt(Age);
	SetRenderScale(FVector2D(Scale, Scale));
	// 위로 떠오른다 (화면 좌표에서 위는 -Y)
	const float Rise = RiseDistance * FMath::Clamp(Age / Lifetime, 0.f, 1.f);
	SetRenderTranslation(FVector2D(0.f, -Rise));
	SetRenderOpacity(OpacityAt(Age));
}
