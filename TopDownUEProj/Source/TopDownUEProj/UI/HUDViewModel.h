#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "HUDViewModel.generated.h"

class APlayerCharacter;
class ATopDownGameState;
class UHealthComponent;

/**
 * HUD의 상태(ViewModel). HP, 처치 수, 스킬 쿨타임을 FieldNotify 프로퍼티로 가진다.
 *
 * - 상태는 ViewModel, 표현은 View(WBP_HUD) — MVVM 역할 분리.
 *   ViewModel은 "목표 값"만 가진다. HP바 지연 감소 같은 화면 연출은 View가 한다.
 * - HP와 처치 수는 HealthComponent/GameState의 델리게이트를 구독해서 바뀔 때만 갱신한다.
 * - 쿨타임은 매 프레임 바뀌는 값이라 HUD가 Tick에서 UpdateCooldowns로 넣어 준다.
 *   UE_MVVM_SET_PROPERTY_VALUE는 값이 실제로 바뀔 때만 알리므로, 준비된 상태에서는 알림이 나가지 않는다.
 * - View 쪽은 AddFieldValueChangedDelegate로 구독한다. 에디터 MVVM 바인딩(View Bindings)을 쓰지 않는 이유:
 *   MCP로는 WBP의 MVVM 바인딩 데이터를 편집할 수 없어서, 연결을 C++에서 한다. 구조(상태/표현 분리)는 같다.
 */
UCLASS(BlueprintType)
class TOPDOWNUEPROJ_API UHUDViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	// 플레이어의 HP를 구독한다. 다른 플레이어로 바꾸면 이전 구독은 해제한다.
	void BindPlayer(APlayerCharacter* Player);
	void BindGameState(ATopDownGameState* GameState);

	// 플레이어의 쿨타임을 읽어 반영한다. HUD Tick에서 호출한다.
	void UpdateCooldowns(const APlayerCharacter* Player);

	float GetCurrentHealth() const { return CurrentHealth; }
	float GetMaxHealth() const { return MaxHealth; }
	float GetHealthPercent() const { return HealthPercent; }
	int32 GetKillCount() const { return KillCount; }
	float GetDashCooldownRemaining() const { return DashCooldownRemaining; }
	float GetDashCooldownRatio() const { return DashCooldownRatio; }
	float GetShotgunCooldownRemaining() const { return ShotgunCooldownRemaining; }
	float GetShotgunCooldownRatio() const { return ShotgunCooldownRatio; }
	float GetUltimateRatio() const { return UltimateRatio; }
	bool IsUltimateReady() const { return bUltimateReady; }

private:
	UFUNCTION()
	void HandleHealthChanged(UHealthComponent* Health, float NewHealth, float NewMaxHealth, float Delta);

	UFUNCTION()
	void HandleKillCountChanged(int32 NewKillCount);

	void SetHealth(float NewHealth, float NewMaxHealth);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float CurrentHealth = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float MaxHealth = 0.f;

	// 0~1. HP바의 목표 값
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float HealthPercent = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	int32 KillCount = 0;

	// 남은 쿨타임(초)과 비율(1 = 방금 씀, 0 = 준비됨)
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float DashCooldownRemaining = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float DashCooldownRatio = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float ShotgunCooldownRemaining = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float ShotgunCooldownRatio = 0.f;

	// 필살기 게이지 (0~1)와 사용 가능 여부
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	float UltimateRatio = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD", meta = (AllowPrivateAccess = "true"))
	bool bUltimateReady = false;

	TWeakObjectPtr<UHealthComponent> BoundHealth;
	TWeakObjectPtr<ATopDownGameState> BoundGameState;
};
