#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CooldownRingWidget.generated.h"

class APlayerCharacter;
class UImage;
class UMaterialInstanceDynamic;

/**
 * 플레이어 발밑 링. WBP_MeleeRing의 부모 클래스다. (처음에는 근접 쿨타임 링이었다)
 *
 * - 콤보 단계: 1·2타 뒤에 3칸 중 친 칸 수를 채워 보여 주고, 콤보가 끊길 때까지 서서히 흐려진다.
 * - 차징: 좌클릭을 꾹 누르는 동안 진행도를 한 원으로 채우고, 다 차면 강조 색으로 바꾼다.
 * - 그 밖에는 화면을 가리지 않도록 숨긴다.
 * - 원형 채움과 칸 나눔은 M_RadialProgress의 "Progress", "Segments" 파라미터로 그린다. 텍스처가 필요 없다.
 * - 상태는 플레이어에게 직접 물어본다(폴링). 값이 매 프레임 바뀌는 연출이라 이벤트로 받을 이유가 없다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API UCooldownRingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetPlayer(APlayerCharacter* InPlayer);

	// 테스트와 디버그용: 마지막으로 그린 채움 비율과 표시 여부
	float GetDisplayedProgress() const { return DisplayedProgress; }
	bool IsRingShown() const { return bShown; }

	// 콤보 칸 수 (1타, 2타, 3타)
	static constexpr int32 ComboSegments = 3;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> RingImage;

	// 좌클릭을 꾹 누르는 동안(차징) 링 색
	UPROPERTY(EditDefaultsOnly, Category = "Charge")
	FLinearColor ChargeColor = FLinearColor(1.f, 1.f, 1.f);

	// 차징이 다 찼을 때 링 색 (지금 떼면 강공격)
	UPROPERTY(EditDefaultsOnly, Category = "Charge")
	FLinearColor ChargeFullColor = FLinearColor(1.f, 0.4f, 0.05f);

	// 콤보가 끊기기 직전의 투명도 (방금 때렸을 때는 1)
	UPROPERTY(EditDefaultsOnly, Category = "Combo", meta = (ClampMin = "0", ClampMax = "1"))
	float ComboMinOpacity = 0.25f;

private:
	void Refresh(float DeltaSeconds);

	TWeakObjectPtr<APlayerCharacter> Player;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	FLinearColor BaseColor = FLinearColor(1.f, 0.85f, 0.1f);
	float DisplayedProgress = 1.f;
	bool bShown = false;
};
