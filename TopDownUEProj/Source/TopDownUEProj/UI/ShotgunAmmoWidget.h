#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShotgunAmmoWidget.generated.h"

class APlayerCharacter;
class UImage;
class UMaterialInstanceDynamic;

/**
 * 캐릭터 오른쪽의 샷건 탄 표시. WBP_ShotgunAmmo의 부모 클래스다.
 *
 * - 남은 탄을 네모(탄피 모양) 두 개로 보여 준다. 쓴 탄은 흐리게.
 * - 둘레의 링이 쿨타임을 보여 준다: 재장전 중에는 시계 방향으로 차오르고, 다 차면 탄 두 개가 다시 밝아진다.
 *   탄이 남아 있으면 링은 꽉 찬 상태(쏠 수 있음)로 흐리게 둔다.
 * - 화면 공간 위젯이라 캐릭터가 어느 쪽을 보든 화면에서 항상 같은 자리(오른쪽)에 보인다.
 * - 상태는 플레이어에게 직접 물어본다(폴링). 발밑 링(UCooldownRingWidget)과 같은 방식이다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API UShotgunAmmoWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetPlayer(APlayerCharacter* InPlayer);

	// 테스트와 디버그용
	int32 GetShownAmmo() const { return ShownAmmo; }
	float GetShownRingProgress() const { return ShownRingProgress; }
	bool IsShowingFlame() const { return bShowingFlame; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> RingImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ShellImage0;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ShellImage1;

	// 탄피 아래쪽의 황동 띠 (샷건 탄처럼 보이게: 빨간 몸통 + 아래 짧은 노란 띠)
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ShellBase0;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ShellBase1;

	// 남은 탄 / 쓴 탄 색 (몸통)
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor ShellReadyColor = FLinearColor(0.85f, 0.08f, 0.06f);

	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor ShellSpentColor = FLinearColor(0.15f, 0.06f, 0.06f, 0.6f);

	// 남은 탄 / 쓴 탄 색 (황동 띠)
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor BaseReadyColor = FLinearColor(1.f, 0.78f, 0.2f);

	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor BaseSpentColor = FLinearColor(0.2f, 0.16f, 0.06f, 0.6f);

	// 재장전 중 링 색 / 쏠 수 있을 때 링 색
	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor RingReloadColor = FLinearColor(1.f, 0.62f, 0.15f);

	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor RingReadyColor = FLinearColor(0.9f, 0.85f, 0.75f);

	/**
	 * 불타는 탄약: 탄 뒤에 타오르는 불꽃(M_UIFlame, 시간으로 일렁임)을 보이고,
	 * 링은 재장전 대신 남은 지속 시간을 노란색으로 보여 준다(가득 → 점점 줄어듦). 링 하나를 두 용도로 다시 쓴다.
	 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> FlameImage;

	UPROPERTY(EditDefaultsOnly, Category = "Ammo")
	FLinearColor RingBurningColor = FLinearColor(1.f, 0.85f, 0.1f);

private:
	void Refresh();

	TWeakObjectPtr<APlayerCharacter> Player;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	int32 ShownAmmo = 0;
	float ShownRingProgress = 1.f;
	bool bShowingFlame = false;
};
