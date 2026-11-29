#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GroundDecorator.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * 아레나 바닥에 잔디와 야생화를 흩뿌리는 장식 액터. 판정과 무관하고 보여 주기만 한다.
 *
 * - 픽셀(복셀) 느낌을 맞추려고 잔디 잎과 꽃을 작은 큐브로 만든다. 바닥 머티리얼(M_PixelGround)이
 *   12cm 칸으로 끊어 그리는 것과 같은 결이다.
 * - 종류마다 InstancedStaticMesh 하나씩: 잎 수천 개도 드로우콜은 종류 수만큼이다.
 * - 배치는 OnConstruction에서 고정 시드로 만든다. 에디터에서 바로 보이고, 게임에서도 같은 배치가 나온다.
 *   폴리지 툴은 MCP로 다룰 수 없어서 이 방법을 썼다.
 * - 충돌 없음, 그림자 없음 (작은 큐브 수천 개의 그림자는 비용에 비해 얻는 게 없다).
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AGroundDecorator : public AActor
{
	GENERATED_BODY()

public:
	AGroundDecorator();

	virtual void OnConstruction(const FTransform& Transform) override;

	// 다시 배치한다 (테스트와 에디터용)
	void Regenerate();

	int32 GetGrassInstanceCount() const;
	int32 GetFlowerInstanceCount() const;
	int32 GetHedgeInstanceCount() const;
	int32 GetTreeInstanceCount() const;

	// 벽선(WallExtent) 바깥의 장식만 있는 구역인지 (테스트용)
	bool IsOutsideWalls(const FVector2D& LocalPoint) const;

protected:
	// 잔디 잎 (진한 초록, 밝은 초록) — 두 색을 섞어 단조롭지 않게
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> GrassDark;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> GrassLight;

	// 야생화 꽃잎 (흰색, 노랑, 보라)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> FlowerWhite;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> FlowerYellow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> FlowerPurple;

	// 액터 위치를 중심으로 뿌리는 범위(반 크기, cm)
	UPROPERTY(EditAnywhere, Category = "Decoration", meta = (ClampMin = "100", Units = "cm"))
	FVector2D HalfExtent = FVector2D(3900.f, 3900.f);

	// 잔디 덤불 수 (덤불 하나 = 잎 3~5개)
	UPROPERTY(EditAnywhere, Category = "Decoration", meta = (ClampMin = "0"))
	int32 GrassClumps = 2500;

	// 꽃 무리 수 (무리 하나 = 꽃 2~4송이)
	UPROPERTY(EditAnywhere, Category = "Decoration", meta = (ClampMin = "0"))
	int32 FlowerPatches = 220;

	UPROPERTY(EditAnywhere, Category = "Decoration")
	int32 Seed = 1234;

	// 바닥에서 띄우는 높이 (바닥 윗면이 액터 Z라고 본다)
	UPROPERTY(EditAnywhere, Category = "Decoration", meta = (Units = "cm"))
	float GroundOffset = 0.f;

	// ---- 벽 너머 숲 (착시) ----
	// 아레나 벽은 게임에서 숨기고(충돌만 남김), 벽선에 복셀 덤불 울타리를 세운다. 그 바깥에는 바닥·잔디·꽃·고목이 계속 이어져
	// "숲속의 빈터"처럼 보이게 한다. 벽이 세상의 끝이 아니라 숲이 막고 있는 것처럼 보이는 것이 목적이다.

	// 덤불 울타리 블록 (진한 잎, 밝은 잎)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> HedgeDark;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> HedgeLight;

	// 고목 (나무 메시 하나: SM_PixelTree)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Trees;

	// 벽 너머 바닥: 아레나 바닥(M_PixelGround)과 같은 머티리얼의 큰 평면을 살짝 아래에 깐다.
	// 머티리얼이 월드 좌표로 칸을 나누므로 이음매 없이 이어진다. 충돌이 없어서 적 스폰의 바닥 검사에 잡히지 않는다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> OuterGround;

	// 벽선(벽 안쪽 면과 바깥 면 사이) 반 크기. 덤불 울타리를 이 선 위에 세운다.
	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "100", Units = "cm"))
	FVector2D WallExtent = FVector2D(4050.f, 4050.f);

	// 바깥 장식을 뿌리는 끝 (반 크기). 탑다운 카메라가 벽 가까이에서 보는 거리보다 넉넉하게.
	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "100", Units = "cm"))
	FVector2D OuterExtent = FVector2D(7000.f, 7000.f);

	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "0"))
	int32 OuterGrassClumps = 2600;

	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "0"))
	int32 OuterFlowerPatches = 160;

	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "0"))
	int32 TreeCount = 150;

	// 나무끼리 최소 간격, 벽선에서 떨어지는 거리 (가지가 아레나 안을 가리지 않게)
	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "0", Units = "cm"))
	float TreeSpacing = 420.f;

	UPROPERTY(EditAnywhere, Category = "Decoration|Outside", meta = (ClampMin = "0", Units = "cm"))
	float TreeWallMargin = 450.f;

private:
	void AddGrassAndFlowers(FRandomStream& Rng, TFunctionRef<FVector()> RandomPoint, int32 Clumps, int32 Patches,
		TArray<FTransform>& Dark, TArray<FTransform>& Light, TArray<FTransform>& White, TArray<FTransform>& Yellow, TArray<FTransform>& Purple);
	void BuildHedge(FRandomStream& Rng);
	void BuildTrees(FRandomStream& Rng);
};
