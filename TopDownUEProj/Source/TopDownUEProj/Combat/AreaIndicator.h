#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AreaIndicator.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EAreaShape : uint8
{
	// 중심 Origin, 반지름 Radius인 원
	Circle,
	// Origin에서 Direction으로 Length만큼 뻗은 폭 2 x HalfWidth의 직사각형
	Rect,
	// Rect와 같은 직사각형의 ㄷ자 테두리 띠 (앞 변과 양옆 변을 안쪽으로 Thickness만큼, 뒤 변은 없음). 차징 공격의 파도 하나
	RectBand,
};

UENUM(BlueprintType)
enum class EAreaIndicatorMode : uint8
{
	// 공격 예고: 범위 윤곽이 보이고, 안쪽이 Duration 동안 채워진다. 다 차는 순간 공격이 들어온다.
	Telegraph,
	// 공격 순간의 섬광: 꽉 찬 범위가 Duration 동안 사라진다.
	Flash,
};

/**
 * 바닥에 범위를 그리는 표시. 엘리트 적의 공격 예고(돌진 경로, 내려찍기 원)와
 * 공격 순간의 섬광(내려찍기 충격, 대시 베기 궤적)에 같이 쓴다.
 *
 * - 평면 하나에 M_AreaIndicator를 입히고, 모양은 머티리얼이 월드 좌표로 계산한다(M_BlastSector와 같은 방식).
 *   판정 코드와 같은 숫자(중심, 방향, 반지름, 길이, 폭)를 그대로 넘기므로 보이는 범위가 곧 맞는 범위다.
 *   "보고 피할 수 있는 공격"이 되려면 표시와 판정이 정확히 같아야 한다.
 * - 판정은 하지 않는다. 보여 주기만 한다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AAreaIndicator : public AActor
{
	GENERATED_BODY()

public:
	AAreaIndicator();

	virtual void Tick(float DeltaSeconds) override;

	// 바닥 높이(GroundZ)에 원을 그린다.
	void ShowCircle(const FVector& Center, float GroundZ, float Radius, float Duration, EAreaIndicatorMode Mode, const FLinearColor& Color);

	// 바닥 높이(GroundZ)에 Start에서 Direction으로 뻗은 직사각형을 그린다.
	void ShowRect(const FVector& Start, const FVector& Direction, float GroundZ, float Length, float HalfWidth, float Duration,
		EAreaIndicatorMode Mode, const FLinearColor& Color);

	/**
	 * 바닥에 Start에서 Direction으로 Length만큼 뻗은 폭 2 x HalfWidth 직사각형(ShowRect와 같은 모양)의
	 * ㄷ자 테두리 띠를 그린다: 앞 변과 양옆 변을 Thickness 두께로 남기고 안쪽은 비운다. 뒤 변(Start 쪽)은 없다.
	 * 차징 공격의 파도(앞과 옆으로 커지는 사각 테두리)를 판정과 같은 숫자로 보여 준다.
	 * FrontThickness: 앞 변 두께 (0이면 Thickness와 같음). 앞쪽으로 더 길게 커지는 파도용.
	 */
	void ShowRectBand(const FVector& Start, const FVector& Direction, float GroundZ, float Length, float HalfWidth,
		float Thickness, float Duration, EAreaIndicatorMode Mode, const FLinearColor& Color, float FrontThickness = 0.f);

	EAreaShape GetShape() const { return Shape; }
	EAreaIndicatorMode GetMode() const { return Mode; }
	float GetProgress() const;

	// 표시를 들고 다니는 쪽(적)이 직접 지울 때. 공격이 취소되면 예고도 지운다.
	void Dismiss();

	// 소유자가 표시를 띄우기 편하도록 한 줄로 스폰하는 도우미. Class가 비어 있으면 nullptr.
	static AAreaIndicator* Spawn(UWorld* World, TSubclassOf<AAreaIndicator> Class);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Plane;

private:
	void Begin(float Duration, EAreaIndicatorMode InMode, const FLinearColor& Color);
	void ApplyAnimation();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	EAreaShape Shape = EAreaShape::Circle;
	EAreaIndicatorMode Mode = EAreaIndicatorMode::Telegraph;
	float Duration = 0.5f;
	float Age = 0.f;
};
