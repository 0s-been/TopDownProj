#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TopDownCharacterBase.generated.h"

class ADamageNumberActor;
class UHealthComponent;
class UHitReactionComponent;
class USoundBase;
class UWidgetComponent;
struct FDamageReceivedInfo;

/**
 * 플레이어와 적의 공통 기반 클래스. 상속은 이 한 단계만 둔다.
 *
 * - 공통 기능은 컴포넌트로 붙인다. HealthComponent와 머리 위 HP바(WidgetComponent)를 가지고 있고,
 *   타격감 작업 때 HitReactionComponent를 추가한다.
 * - 회전 방식은 여기서 정하지 않는다. 플레이어는 커서 조준, 적은 AI 포커스로
 *   회전 방식이 서로 다르기 때문에 각 파생 클래스가 정한다.
 * - 사망하면 "몸"에 해당하는 처리(이동 정지, 충돌 끄기)만 한다.
 *   게임 규칙(처치 수, 게임 오버)은 GameMode가 HealthComponent의 OnDeath를 직접 구독해서 처리한다.
 *   그래서 캐릭터는 게임 규칙을 몰라도 된다.
 * - 피격되면 데미지 숫자를 띄운다. 맞은 쪽이 플레이어면 빨강, 아니면(=플레이어가 때림) 노랑.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ATopDownCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	ATopDownCharacterBase();

	UFUNCTION(BlueprintPure, Category = "Health")
	UHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UFUNCTION(BlueprintPure, Category = "Health")
	UHitReactionComponent* GetHitReaction() const { return HitReaction; }

	// 같은 프레임 근처에 들어온 피해를 하나로 합칠지 판단하는 시간(초). 산탄 여러 발을 숫자 하나로 보이게 한다.
	static constexpr float DamageNumberMergeWindow = 0.05f;

	// 이 캐릭터 위에 띄울 데미지 숫자 색. 맞은 쪽이 플레이어면 빨강, 아니면 노랑.
	FLinearColor GetDamageNumberColor() const;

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

	// 피격 연출(플래시, 경직, 넉백, 쉐이크, 피격음). HP 규칙(HealthComponent)과 나눠 둔다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UHitReactionComponent> HitReaction;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> DeathSound;

	// 머리 위 HP바 (화면 공간 위젯이라 카메라 각도와 상관없이 항상 정면으로 보인다). 위젯 클래스는 BP에서 지정한다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UWidgetComponent> OverheadHealth;

	// 피격 시 띄울 데미지 숫자 액터. 비워두면 숫자를 띄우지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<ADamageNumberActor> DamageNumberClass;

private:
	// HealthComponent의 OnDeath에 연결된다.
	UFUNCTION()
	void OnHealthDeath(UHealthComponent* InHealthComponent, AController* Killer);

	// HealthComponent의 OnDamaged에 연결된다. 데미지 숫자를 띄운다.
	UFUNCTION()
	void OnHealthDamaged(UHealthComponent* InHealthComponent, const FDamageReceivedInfo& Info);

	// 마지막으로 띄운 숫자. 짧은 시간 안에 또 맞으면 새로 만들지 않고 이 숫자에 더한다.
	TWeakObjectPtr<ADamageNumberActor> LastDamageNumber;
	double LastDamageNumberTime = -1.0;
};
