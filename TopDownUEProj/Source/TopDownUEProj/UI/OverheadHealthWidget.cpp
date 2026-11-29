#include "UI/OverheadHealthWidget.h"

#include "Combat/HealthComponent.h"
#include "Components/ProgressBar.h"
#include "Engine/World.h"

void UOverheadHealthWidget::SetHealthComponent(UHealthComponent* InHealth)
{
	if (UHealthComponent* Old = Health.Get())
	{
		Old->OnHealthChanged.RemoveDynamic(this, &ThisClass::HandleHealthChanged);
	}

	Health = InHealth;
	if (InHealth)
	{
		InHealth->OnHealthChanged.AddUniqueDynamic(this, &ThisClass::HandleHealthChanged);
		// 처음에는 연출 없이 현재 값으로 맞춘다.
		Bar.Snap(InHealth->GetHealthRatio());
		ApplyToWidgets();
	}
}

void UOverheadHealthWidget::HandleHealthChanged(UHealthComponent* InHealth, float NewHealth, float MaxHealth, float Delta)
{
	const UWorld* World = GetWorld();
	Bar.SetTarget(MaxHealth > 0.f ? NewHealth / MaxHealth : 0.f, World ? World->GetTimeSeconds() : 0.0);
	ApplyToWidgets();
}

void UOverheadHealthWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (const UWorld* World = GetWorld())
	{
		Bar.Tick(World->GetTimeSeconds(), InDeltaTime);
		ApplyToWidgets();
	}
}

void UOverheadHealthWidget::ApplyToWidgets()
{
	if (HealthBar)
	{
		HealthBar->SetPercent(Bar.Front);
	}
	if (HealthBarDelayed)
	{
		HealthBarDelayed->SetPercent(Bar.Delayed);
	}
}

void UOverheadHealthWidget::NativeDestruct()
{
	if (UHealthComponent* Old = Health.Get())
	{
		Old->OnHealthChanged.RemoveDynamic(this, &ThisClass::HandleHealthChanged);
	}
	Super::NativeDestruct();
}
