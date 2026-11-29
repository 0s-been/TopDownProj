#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SlashArcWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;

/**
 * 근접 공격 베기 호. WBP_SlashArc의 부모 클래스다.
 *
 * - 플레이어 발밑에 바닥과 나란히 누운 월드 공간 위젯이다. 위젯 크기를 그 공격의 판정 범위에 맞추므로
 *   (플레이어가 SetDrawSize로 맞춘다) "어디까지 닿는지"가 눈에 보인다.
 * - M_RadialProgress를 재사용한다. 채워진 호는 각도 [Start, Start + Progress] 구간이다(0 = 앞쪽 기준 한 바퀴 비율).
 *   - 정방향: Start를 고정하고 Progress를 0 → Sweep으로 올린다.
 *   - 역방향: 끝을 고정하고 Start를 거꾸로 당긴다. 그래서 콤보 1타와 2타가 서로 반대쪽에서 벤다.
 *   - 회전 베기: Start 0에서 Sweep 1(한 바퀴).
 * - 훑은 뒤 빠르게 사라진다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API USlashArcWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @param StartFrac  호가 시작하는 각도 (한 바퀴 = 1)
	 * @param Sweep      훑는 양 (반원 = 0.5, 한 바퀴 = 1)
	 * @param bReverse   반대 방향으로 훑기
	 * @param InSweepTime 훑는 데 걸리는 시간
	 */
	void Play(float StartFrac = 0.25f, float Sweep = 0.5f, bool bReverse = false, float InSweepTime = SweepTime,
		const FLinearColor& Color = FLinearColor(1.f, 0.95f, 0.7f));

	bool IsPlaying() const { return bPlaying; }

	static constexpr float SweepTime = 0.08f;
	static constexpr float FadeTime = 0.12f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ArcImage;

private:
	void Apply();
	void SetArcVisible(bool bVisible);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ArcMaterial;

	float Age = 0.f;
	float PlayStart = 0.25f;
	float PlaySweep = 0.5f;
	float PlaySweepTime = SweepTime;
	bool bPlayReverse = false;
	bool bPlaying = false;
};
