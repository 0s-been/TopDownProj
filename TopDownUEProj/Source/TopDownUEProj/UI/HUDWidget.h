#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "UI/DelayedBar.h"
#include "HUDWidget.generated.h"

class UHUDViewModel;
class UImage;
class UMaterialInstanceDynamic;
class UProgressBar;
class UTextBlock;

/**
 * 게임 중 HUD(View). WBP_HUD의 부모 클래스다.
 *
 * - 왼쪽 아래: HP바(앞쪽 + 빨간 지연 바)와 "현재/최대" 숫자
 * - 오른쪽 아래: 대시 스킬 아이콘(크게). 오버워치 스타일:
 *   쿨타임 중에는 아이콘이 어두워지고 원형으로 다시 차오르며 가운데에 남은 초가 뜬다. 준비되면 밝아진다.
 *   (샷건은 탄 수가 중요해져서 캐릭터 옆의 탄 표시(UShotgunAmmoWidget)로 옮겼다)
 * - 위쪽: 처치 수
 *
 * ViewModel의 값 변경 알림만 받아서 그린다. 로직은 없다.
 * 레이아웃은 WBP에서 정한다. 아래 이름의 위젯만 있으면 된다(BindWidget).
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API UHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetViewModel(UHUDViewModel* InViewModel);
	UHUDViewModel* GetViewModel() const { return ViewModel; }

	const FDelayedBar& GetHealthBarState() const { return HealthBarState; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBarDelayed;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KillCountText;

	// 스킬 아이콘: M_RadialProgress 머티리얼이 걸린 Image. "Progress"(0~1)로 차오름을 그린다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> DashIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DashCooldownText;

	/**
	 * 필살기 아이콘(대시 옆). 게이지만큼 원형으로 차오른다(M_RadialProgress의 Progress).
	 * 다 차면: 아이콘이 심장 박동처럼 두 번씩 뛰고(UltimatePulse 고리가 퍼지며 사라짐),
	 * 은하수처럼 빛이 소용돌이치며 모여드는 효과(UltimateGalaxy, M_UIGalaxy)가 켜진다. 박동은 화면 연출이라 위젯 Tick에서 한다.
	 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> UltimateIcon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> UltimateGalaxy;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> UltimatePulse;

	// 심장 박동 주기와 크기
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Ultimate", meta = (ClampMin = "0.2", Units = "s"))
	float HeartbeatPeriod = 0.9f;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Ultimate", meta = (ClampMin = "0"))
	float HeartbeatScale = 0.14f;

public:
	// 테스트용: 필살기 준비 연출(은하수·박동)이 켜져 있는지, 지금 아이콘 크기 배율
	bool IsUltimateEffectShown() const { return bUltimateShown; }
	float GetUltimateIconScale() const { return UltimateIconScale; }
	// 박동 곡선: 주기 안 시각(초) → 0~1 (두 번 뛰는 "두근")
	float HeartbeatAt(float Time) const;

protected:

private:
	// ViewModel의 FieldNotify 알림을 받는다.
	void HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

	void RefreshHealth(bool bSnap);
	void RefreshKillCount();
	void RefreshSkill(UImage* Icon, UMaterialInstanceDynamic* Material, UTextBlock* Text, float Remaining, float Ratio);
	void RefreshAll(bool bSnapHealth);
	void Unbind();

	UPROPERTY(Transient)
	TObjectPtr<UHUDViewModel> ViewModel;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DashMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> UltimateMaterial;

	void RefreshUltimate();
	bool bUltimateShown = false;
	float UltimateIconScale = 1.f;
	double UltimateReadySince = 0.0;

	FDelayedBar HealthBarState;
};
