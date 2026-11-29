#include "UI/DamageNumberActor.h"

#include "Components/WidgetComponent.h"
#include "UI/DamageNumberWidget.h"

ADamageNumberActor::ADamageNumberActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Widget = CreateDefaultSubobject<UWidgetComponent>(TEXT("Widget"));
	RootComponent = Widget;
	Widget->SetWidgetSpace(EWidgetSpace::Screen);
	Widget->SetDrawSize(FVector2D(120.f, 50.f));
	Widget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Widget->SetGenerateOverlapEvents(false);

	// 팝 연출 시간에 맞춰 사라진다.
	InitialLifeSpan = UDamageNumberWidget::Lifetime;
}

UDamageNumberWidget* ADamageNumberActor::GetNumberWidget() const
{
	if (!Widget)
	{
		return nullptr;
	}
	// 스폰 직후에는 위젯이 아직 만들어지지 않았을 수 있으므로 필요하면 지금 만든다.
	if (!Widget->GetUserWidgetObject())
	{
		Widget->InitWidget();
	}
	return Cast<UDamageNumberWidget>(Widget->GetUserWidgetObject());
}

void ADamageNumberActor::Show(float InAmount, const FLinearColor& InColor)
{
	Amount = InAmount;
	Color = InColor;

	// 여러 숫자가 같은 자리에 겹치지 않게 좌우로 조금 흩뿌린다.
	const FVector2D Scatter = FMath::RandPointInCircle(ScatterRadius);
	AddActorWorldOffset(FVector(Scatter.X, Scatter.Y, 0.f));

	if (UDamageNumberWidget* NumberWidget = GetNumberWidget())
	{
		NumberWidget->Show(Amount, Color);
	}
}

void ADamageNumberActor::AddAmount(float InAmount)
{
	Amount += InAmount;
	if (UDamageNumberWidget* NumberWidget = GetNumberWidget())
	{
		NumberWidget->AddAmount(InAmount);
	}
	// 합쳐질 때마다 다시 튀어나오므로 수명도 다시 채운다.
	SetLifeSpan(UDamageNumberWidget::Lifetime);
}

float ADamageNumberActor::GetAmount() const
{
	return Amount;
}
