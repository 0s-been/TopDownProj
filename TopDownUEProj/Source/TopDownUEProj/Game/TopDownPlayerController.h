#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TopDownPlayerController.generated.h"

class APlayerCharacter;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * 입력, 커서 조준, UI 전환을 담당한다. UI 전환(일시정지, 게임 오버)은 5단계에서 추가한다.
 *
 * - Enhanced Input 에셋(IMC, IA)은 BP_TopDownPlayerController에서 지정한다.
 *   C++에서 에셋 경로를 하드코딩하지 않기 위해서다.
 * - 입력을 해석해서 APlayerCharacter의 행동 함수를 호출하기만 한다. 행동 규칙(쿨다운, 판정)은 캐릭터가 가진다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API ATopDownPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATopDownPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	// Axis2D. X = 좌우(D/A), Y = 앞뒤(W/S)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MeleeAttackAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ShotgunAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> DashAction;

private:
	void OnMove(const FInputActionValue& Value);
	void OnMeleeAttack();
	void OnShotgun();
	void OnDash();

	// 커서가 가리키는 지점을 구해서 캐릭터가 그쪽을 보게 한다.
	void UpdateAim();

	APlayerCharacter* GetPlayerCharacter() const;
};
