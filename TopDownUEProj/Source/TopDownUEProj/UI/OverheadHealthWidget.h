#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/DelayedBar.h"
#include "OverheadHealthWidget.generated.h"

class UHealthComponent;
class UProgressBar;

/**
 * 캐릭터 머리 위 HP바 (플레이어와 적 공통). WBP_OverheadHealth의 부모 클래스다.
 *
 * - HANDOFF 방침대로 ViewModel 없이 단순 위젯으로 만든다. 캐릭터마다 하나씩 생기므로
 *   ViewModel을 두면 객체만 늘고 얻는 게 없다.
 * - HealthComponent의 OnHealthChanged를 구독해서 HUD HP바와 같은 지연 감소 연출(FDelayedBar)을 한다.
 * - 레이아웃(크기, 색)은 WBP에서 정한다. 이름이 맞는 ProgressBar 두 개만 있으면 된다(BindWidget).
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API UOverheadHealthWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetHealthComponent(UHealthComponent* InHealth);

	// 테스트와 디버그용: 현재 표시 중인 비율
	const FDelayedBar& GetBarState() const { return Bar; }

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	// 앞쪽 바: 실제 HP
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

	// 뒤쪽 빨간 바: 깎인 구간을 잠시 보여 준다
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBarDelayed;

private:
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* InHealth, float NewHealth, float MaxHealth, float Delta);

	void ApplyToWidgets();

	TWeakObjectPtr<UHealthComponent> Health;
	FDelayedBar Bar;
};
