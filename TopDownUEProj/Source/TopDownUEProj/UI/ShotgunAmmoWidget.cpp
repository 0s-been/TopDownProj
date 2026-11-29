#include "UI/ShotgunAmmoWidget.h"

#include "Character/PlayerCharacter.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName ProgressParam(TEXT("Progress"));
	const FName ColorParam(TEXT("Color"));
}

void UShotgunAmmoWidget::SetPlayer(APlayerCharacter* InPlayer)
{
	Player = InPlayer;
	Refresh();
}

void UShotgunAmmoWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RingMaterial = RingImage ? RingImage->GetDynamicMaterial() : nullptr;
	Refresh();
}

void UShotgunAmmoWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Refresh();
}

void UShotgunAmmoWidget::Refresh()
{
	const APlayerCharacter* P = Player.Get();
	ShownAmmo = P ? P->GetShotgunAmmo() : 2;
	const bool bBurning = P && P->IsShotgunBurning();
	const bool bReloading = ShownAmmo <= 0 && !bBurning;

	// 링: 불타는 중이면 남은 시간(노랑, 가득 → 줄어듦), 재장전 중이면 지난 비율만큼 차오르고, 아니면 꽉 찬 상태
	if (bBurning)
	{
		ShownRingProgress = P->GetShotgunBurnRatio();
	}
	else
	{
		ShownRingProgress = bReloading && P ? 1.f - P->GetSkillCooldownRatio(EPlayerSkill::Shotgun) : 1.f;
	}
	if (RingMaterial)
	{
		RingMaterial->SetScalarParameterValue(ProgressParam, ShownRingProgress);
		RingMaterial->SetVectorParameterValue(ColorParam, bBurning ? RingBurningColor : (bReloading ? RingReloadColor : RingReadyColor));
	}
	if (RingImage)
	{
		RingImage->SetRenderOpacity((bReloading || bBurning) ? 1.f : 0.45f);
	}
	bShowingFlame = bBurning;
	if (FlameImage)
	{
		FlameImage->SetVisibility(bBurning ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// 탄: 남은 수만큼 밝게 (왼쪽부터)
	UImage* Shells[] = { ShellImage0.Get(), ShellImage1.Get() };
	UImage* Bases[] = { ShellBase0.Get(), ShellBase1.Get() };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Shells); ++i)
	{
		const bool bReady = i < ShownAmmo;
		if (Shells[i])
		{
			Shells[i]->SetColorAndOpacity(bReady ? ShellReadyColor : ShellSpentColor);
		}
		if (Bases[i])
		{
			Bases[i]->SetColorAndOpacity(bReady ? BaseReadyColor : BaseSpentColor);
		}
	}
}
