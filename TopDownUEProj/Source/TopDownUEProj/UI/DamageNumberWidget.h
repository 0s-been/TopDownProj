#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DamageNumberWidget.generated.h"

class UTextBlock;

/**
 * 데미지 숫자 위젯. WBP_DamageNumber의 부모 클래스다.
 *
 * "팝" 연출 (UMG 애니메이션 대신 코드로 계산한다 — MCP로는 위젯 애니메이션 트랙을 만들 수 없고,
 *  코드로 두면 수치를 테스트로 확인할 수 있다):
 *  1) 0 ~ PopUpTime: 작게(0.5배) 시작해서 크게(PopScale배) 튀어나온다
 *  2) ~ PopSettleTime: 원래 크기(1배)로 돌아온다
 *  3) 전체 시간 동안 위로 떠오르고, FadeStart 이후 투명해진다
 *  - 숫자가 더해지면(산탄 합산) 처음부터 다시 튀어나온다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API UDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Show(float Amount, const FLinearColor& Color);
	void AddAmount(float Amount);

	float GetAmount() const { return Amount; }

	// 나이(초)에 따른 크기 배율. 테스트에서 팝 모양을 확인할 때 쓴다.
	static float ScaleAt(float Age);
	// 나이(초)에 따른 불투명도
	static float OpacityAt(float Age);

	static constexpr float PopUpTime = 0.07f;
	static constexpr float PopSettleTime = 0.2f;
	static constexpr float PopScale = 1.6f;
	static constexpr float FadeStart = 0.45f;
	static constexpr float Lifetime = 0.8f;
	// 전체 시간 동안 위로 떠오르는 거리(화면 픽셀)
	static constexpr float RiseDistance = 50.f;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NumberText;

private:
	void ApplyVisual();

	float Amount = 0.f;
	float Age = 0.f;
};
