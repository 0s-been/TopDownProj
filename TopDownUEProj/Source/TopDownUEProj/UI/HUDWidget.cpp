#include "UI/HUDWidget.h"

#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/HUDViewModel.h"

namespace
{
	const FName ProgressParam(TEXT("Progress"));
	// 쿨타임 중 아이콘 밝기. 준비되면 1(밝게)
	constexpr float CoolingOpacity = 0.45f;
}

void UHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 스킬 아이콘 전용 머티리얼 인스턴스. 같은 MI를 쓰는 다른 위젯과 채움이 섞이지 않게 하기 위해서다.
	DashMaterial = DashIcon ? DashIcon->GetDynamicMaterial() : nullptr;
	RefreshAll(true);
}

void UHUDWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UHUDWidget::SetViewModel(UHUDViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;

	if (ViewModel)
	{
		// 필드마다 따로 연결하지 않고 하나의 처리 함수로 받는다. 어떤 필드가 바뀌었는지는 FieldId로 구분한다.
		const auto Delegate = INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelChanged);
		using FDesc = UHUDViewModel::FFieldNotificationClassDescriptor;
		for (const UE::FieldNotification::FFieldId& Field : {
			FDesc::HealthPercent, FDesc::CurrentHealth, FDesc::MaxHealth, FDesc::KillCount,
			FDesc::DashCooldownRemaining, FDesc::DashCooldownRatio })
		{
			ViewModel->AddFieldValueChangedDelegate(Field, Delegate);
		}
	}
	RefreshAll(true);
}

void UHUDWidget::Unbind()
{
	if (ViewModel)
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
}

void UHUDWidget::HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	using FDesc = UHUDViewModel::FFieldNotificationClassDescriptor;
	if (FieldId == FDesc::HealthPercent || FieldId == FDesc::CurrentHealth || FieldId == FDesc::MaxHealth)
	{
		RefreshHealth(false);
	}
	else if (FieldId == FDesc::KillCount)
	{
		RefreshKillCount();
	}
	else if (ViewModel)
	{
		RefreshSkill(DashIcon, DashMaterial, DashCooldownText, ViewModel->GetDashCooldownRemaining(), ViewModel->GetDashCooldownRatio());
	}
}

void UHUDWidget::RefreshAll(bool bSnapHealth)
{
	RefreshHealth(bSnapHealth);
	RefreshKillCount();
	const float DashRemaining = ViewModel ? ViewModel->GetDashCooldownRemaining() : 0.f;
	const float DashRatio = ViewModel ? ViewModel->GetDashCooldownRatio() : 0.f;
	RefreshSkill(DashIcon, DashMaterial, DashCooldownText, DashRemaining, DashRatio);
}

void UHUDWidget::RefreshHealth(bool bSnap)
{
	const float Percent = ViewModel ? ViewModel->GetHealthPercent() : 1.f;
	if (bSnap)
	{
		HealthBarState.Snap(Percent);
	}
	else
	{
		const UWorld* World = GetWorld();
		HealthBarState.SetTarget(Percent, World ? World->GetTimeSeconds() : 0.0);
	}

	if (HealthBar)
	{
		HealthBar->SetPercent(HealthBarState.Front);
	}
	if (HealthBarDelayed)
	{
		HealthBarDelayed->SetPercent(HealthBarState.Delayed);
	}
	if (HealthText && ViewModel)
	{
		HealthText->SetText(FText::Format(NSLOCTEXT("TopDownHUD", "HealthFormat", "{0} / {1}"),
			FText::AsNumber(FMath::CeilToInt(ViewModel->GetCurrentHealth())), FText::AsNumber(FMath::RoundToInt(ViewModel->GetMaxHealth()))));
	}
}

void UHUDWidget::RefreshKillCount()
{
	if (KillCountText)
	{
		KillCountText->SetText(FText::Format(NSLOCTEXT("TopDownHUD", "KillFormat", "처치 {0}"),
			FText::AsNumber(ViewModel ? ViewModel->GetKillCount() : 0)));
	}
}

void UHUDWidget::RefreshSkill(UImage* Icon, UMaterialInstanceDynamic* Material, UTextBlock* Text, float Remaining, float Ratio)
{
	const bool bCooling = Remaining > 0.f;

	// 원형 채움: 방금 쓰면 비어 있고(0), 준비되면 꽉 찬다(1)
	if (Material)
	{
		Material->SetScalarParameterValue(ProgressParam, 1.f - Ratio);
	}
	if (Icon)
	{
		Icon->SetRenderOpacity(bCooling ? CoolingOpacity : 1.f);
	}
	if (Text)
	{
		// 1초 이상이면 정수, 1초 미만이면 소수 첫째 자리까지 (오버워치처럼)
		FNumberFormattingOptions Format;
		Format.MinimumFractionalDigits = Remaining < 1.f ? 1 : 0;
		Format.MaximumFractionalDigits = Remaining < 1.f ? 1 : 0;
		const float Shown = Remaining < 1.f ? Remaining : FMath::CeilToFloat(Remaining);
		Text->SetText(bCooling ? FText::AsNumber(Shown, &Format) : FText::GetEmpty());
	}
}

void UHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 빨간 지연 바만 시간에 따라 움직인다 (화면 연출)
	if (const UWorld* World = GetWorld())
	{
		HealthBarState.Tick(World->GetTimeSeconds(), InDeltaTime);
		if (HealthBarDelayed)
		{
			HealthBarDelayed->SetPercent(HealthBarState.Delayed);
		}
	}
}
