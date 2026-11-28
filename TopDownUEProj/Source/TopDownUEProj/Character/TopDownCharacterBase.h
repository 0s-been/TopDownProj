#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TopDownCharacterBase.generated.h"

class UHealthComponent;

/**
 * 플레이어와 적의 공통 기반 클래스. 상속은 이 한 단계만 둔다.
 *
 * - 공통 기능은 컴포넌트로 붙인다. 지금은 HealthComponent를 가지고 있고,
 *   타격감 작업 때 HitReactionComponent를 추가한다.
 * - 회전 방식은 여기서 정하지 않는다. 플레이어는 커서 조준, 적은 AI 포커스로
 *   회전 방식이 서로 다르기 때문에 각 파생 클래스가 정한다.
 * - 사망하면 "몸"에 해당하는 처리(이동 정지, 충돌 끄기)만 한다.
 *   게임 규칙(처치 수, 게임 오버)은 GameMode가 HealthComponent의 OnDeath를 직접 구독해서 처리한다.
 *   그래서 캐릭터는 게임 규칙을 몰라도 된다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ATopDownCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	ATopDownCharacterBase();

	UFUNCTION(BlueprintPure, Category = "Health")
	UHealthComponent* GetHealthComponent() const { return HealthComponent; }

protected:
	virtual void BeginPlay() override;

	/**
	 * 사망했을 때 공통 처리. 파생 클래스에서 override하면 Super를 호출해야 한다.
	 * 기본 동작: 이동을 멈추고 캡슐 충돌을 끈다. 이후에 들어오는 공격과 이동 막힘을 없애기 위해서다.
	 */
	virtual void HandleDeath(AController* Killer);

	// 사망 연출(사운드, 이펙트, 사라지는 연출)을 BP에서 넣는 이벤트. HandleDeath 마지막에 호출된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Health", meta = (DisplayName = "On Death"))
	void ReceiveDeath(AController* Killer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UHealthComponent> HealthComponent;

private:
	// HealthComponent의 OnDeath에 연결된다.
	UFUNCTION()
	void OnHealthDeath(UHealthComponent* InHealthComponent, AController* Killer);
};
