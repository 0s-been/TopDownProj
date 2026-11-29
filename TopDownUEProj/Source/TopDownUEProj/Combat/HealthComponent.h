#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class AController;
class UDamageType;
class UHealthComponent;

/**
 * 피격 한 번에 대한 정보.
 * HitReactionComponent(피격 연출)와 데미지 넘버가 이 정보를 받아서 사용한다.
 */
USTRUCT(BlueprintType)
struct FDamageReceivedInfo
{
	GENERATED_BODY()

	// 실제로 깎인 HP. 남은 HP보다 큰 데미지가 들어오면 남은 HP만큼으로 잘린다.
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	float Damage = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	FVector HitLocation = FVector::ZeroVector;

	// 공격이 날아온 방향 (공격자 → 피격자). 넉백 방향으로 그대로 쓴다.
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	FVector ShotDirection = FVector::ZeroVector;

	// 공격 종류. UDamageType은 CDO로만 쓰이므로 인스턴스 대신 클래스를 넘긴다.
	// 넉백 세기, 경직 시간 같은 타격감 수치는 GetDefault로 이 클래스에서 읽는다.
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	TSubclassOf<UDamageType> DamageTypeClass;

	// 데미지를 준 액터 (근접 공격이면 캐릭터, 원거리 적이면 탄 액터)
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	TObjectPtr<AActor> DamageCauser = nullptr;

	// 공격한 쪽의 컨트롤러. 처치 판정(누가 죽였는지)에 쓴다.
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	TObjectPtr<AController> InstigatedBy = nullptr;
};

// HP가 바뀔 때마다 호출된다. Delta는 음수면 피해, 양수면 회복, 0이면 초기화다.
// HP바 지연 감소 연출에서 Delta의 부호로 "깎임/회복"을 구분한다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnHealthChangedSignature, UHealthComponent*, HealthComponent, float, NewHealth, float, MaxHealth, float, Delta);

// 피해가 실제로 적용됐을 때만 호출된다. 무적 시간이나 사망 후에 들어온 공격으로는 호출되지 않는다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDamagedSignature, UHealthComponent*, HealthComponent, const FDamageReceivedInfo&, Info);

// HP가 0이 되는 순간 한 번만 호출된다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDeathSignature, UHealthComponent*, HealthComponent, AController*, Killer);

/**
 * HP 규칙을 담당하는 컴포넌트. 플레이어와 적이 함께 쓴다.
 *
 * - 데미지는 엔진 표준 흐름(ApplyPointDamage → TakeDamage)으로 들어온다.
 *   이 컴포넌트가 소유 액터의 OnTakePointDamage에 직접 연결되므로,
 *   액터마다 TakeDamage를 override해서 전달하는 코드를 쓰지 않아도 된다.
 * - HP 규칙(감소, 회복, 무적, 사망)만 다룬다. 피격 연출은 HitReactionComponent가
 *   OnDamaged를 구독해서 처리한다. 둘은 바뀌는 이유가 다르기 때문에 나눈다.
 * - 사망해도 액터를 직접 파괴하지 않는다. 사망 후 처리(래그돌, 게임 오버, 처치 수)는
 *   OnDeath를 구독한 쪽이 결정한다.
 */
UCLASS(ClassGroup = (TopDown), meta = (BlueprintSpawnableComponent))
class TOPDOWNUEPROJ_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	/**
	 * 최대 HP를 바꾸고 HP를 가득 채운다. DataAsset(UEnemyData 등)의 수치를 적용할 때 쓴다.
	 * BeginPlay 이후에 호출해도 된다.
	 */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void InitializeHealth(float NewMaxHealth);

	/**
	 * HP를 회복한다. 최대 HP를 넘지 않는다. 사망한 상태에서는 회복하지 않는다.
	 * @return 실제로 회복된 양. 0이면 회복되지 않은 것이다 (회복 아이템을 소모할지 판단할 때 쓴다).
	 */
	UFUNCTION(BlueprintCallable, Category = "Health")
	float Heal(float Amount);

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetMaxHealth() const { return MaxHealth; }

	// 0~1 사이의 HP 비율. HUD ViewModel이 HP바 목표 값으로 쓴다.
	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealthRatio() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsDead() const { return Health <= 0.f; }

	// 피격 후 무적 시간 중인지 여부
	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsInvincible() const;

	// 지금부터 Seconds초 동안 무적 (이미 더 긴 무적이 있으면 그대로). 필살기처럼 연출 중에 맞지 않아야 할 때 쓴다.
	void GrantInvincibility(float Seconds);

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnDamagedSignature OnDamaged;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnDeathSignature OnDeath;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Health", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	/**
	 * 피격 후 데미지를 무시하는 시간(초). 0이면 무적 시간이 없다.
	 * 플레이어는 연속 피격을 막기 위해 값을 주고, 적은 0으로 둔다.
	 * 적에게 무적 시간이 있으면 산탄 여러 발 중 첫 발만 들어가기 때문이다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Health", meta = (ClampMin = "0", Units = "s"))
	float InvincibilityDuration = 0.f;

private:
	// 소유 액터의 OnTakePointDamage에 연결된다. 시그니처는 FTakePointDamageSignature와 같아야 한다.
	UFUNCTION()
	void HandleTakePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation,
		UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection,
		const UDamageType* DamageType, AActor* DamageCauser);

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Health")
	float Health = 0.f;

	// 무적이 끝나는 월드 시간. 타이머 대신 시간을 기록해 두고 비교만 한다.
	// GetTimeSeconds는 일시정지 중에 멈추므로, 일시정지 동안 무적 시간이 흘러가지 않는다.
	double InvincibleUntilTime = 0.0;
};
