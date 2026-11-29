#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DamageNumberActor.generated.h"

class UDamageNumberWidget;
class UWidgetComponent;

/**
 * 맞은 위치에 잠깐 떠 있는 데미지 숫자. 화면 공간 WidgetComponent 하나만 가진다.
 *
 * - 월드 위치를 화면으로 옮기는 일은 WidgetComponent가 해 주므로, 숫자는 맞은 캐릭터 위에 고정된다.
 *   캐릭터가 움직여도 숫자는 맞은 자리에 남는다(타격 위치를 기억하게 한다).
 * - 팝 연출은 위젯(UDamageNumberWidget)이 하고, 액터는 수명만 관리한다.
 * - 여러 숫자가 겹치지 않도록 좌우로 조금 흩뿌린다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ADamageNumberActor : public AActor
{
	GENERATED_BODY()

public:
	ADamageNumberActor();

	void Show(float Amount, const FLinearColor& Color);
	void AddAmount(float Amount);

	float GetAmount() const;
	FLinearColor GetColor() const { return Color; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UWidgetComponent> Widget;

	// 좌우로 흩뿌리는 최대 거리(cm)
	UPROPERTY(EditDefaultsOnly, Category = "DamageNumber", meta = (ClampMin = "0", Units = "cm"))
	float ScatterRadius = 25.f;

private:
	UDamageNumberWidget* GetNumberWidget() const;

	// 위젯이 아직 만들어지지 않았을 때를 대비해 값을 따로 들고 있는다.
	float Amount = 0.f;
	FLinearColor Color = FLinearColor::White;
};
