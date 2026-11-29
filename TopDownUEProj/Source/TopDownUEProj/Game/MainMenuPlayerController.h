#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuPlayerController.generated.h"

class ACameraActor;
class ACharacter;
class UMainMenuWidget;
class USoundBase;

/**
 * 메인 메뉴 맵(L_MainMenu)의 컨트롤러. 메뉴 위젯을 띄우고 버튼 동작(시작/종료)을 처리한다.
 * 게임 중 컨트롤러(ATopDownPlayerController)와 나눈 이유: 메뉴에는 조준, 전투 입력이 없다.
 *
 * 배경 연출: 기본 맵(BackgroundLevel)을 그대로 불러와 깔고, 플레이어 캐릭터를 오른쪽(+X)으로 계속 걷게 한다.
 * 카메라는 걷는 방향에 수직(옆모습)으로 붙어 따라가서 캐릭터가 늘 화면 가운데에 있다. 끝에 닿으면 화면을 어둡게
 * 가렸다가 처음 자리로 돌려놓는다. 캐릭터는 게임과 같은 클래스라 검이 바닥에 끌리며 불똥이 튀는 연출이 그대로 나온다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API AMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMainMenuPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	void StartGame();
	void QuitToDesktop();

	// 테스트용
	ACharacter* GetWalker() const { return Walker.Get(); }
	ACameraActor* GetMenuCamera() const { return MenuCamera.Get(); }

	// 배경 걷기 한 프레임 (PlayerTick이 부르고, 테스트에서도 부른다)
	void UpdateWalk(float DeltaTime);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UMainMenuWidget> MainMenuClass;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> MenuMusic;

	// 시작 버튼을 누르면 열 게임 맵
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	FName GameLevelName = TEXT("L_Arena");

	// ---- 배경 ----
	// 메뉴 뒤에 깔 맵. 기본 맵을 그대로 불러오므로 맵을 고치면 메뉴 배경도 같이 바뀐다.
	UPROPERTY(EditDefaultsOnly, Category = "Background")
	TSoftObjectPtr<UWorld> BackgroundLevel;

	// 걷는 캐릭터 (게임의 플레이어 BP)
	UPROPERTY(EditDefaultsOnly, Category = "Background")
	TSubclassOf<ACharacter> WalkerClass;

	// 걷기 시작 위치와 끝 X. 끝에 닿으면 시작 위치로 돌아간다.
	// 북쪽 벽(Y 4000) 가까이를 걸어서, 캐릭터 뒤로 픽셀 벽과 그 너머 고목 숲이 배경으로 보이게 한다
	// (고목은 벽 바깥에만 있어서 카메라와 캐릭터 사이를 가리지 않는다).
	UPROPERTY(EditDefaultsOnly, Category = "Background")
	FVector WalkStart = FVector(-3300.f, 2800.f, 120.f);

	UPROPERTY(EditDefaultsOnly, Category = "Background")
	float WalkEndX = 3300.f;

	// 메뉴에서는 게임보다 천천히, 무게감 있게 걷는다 (검 끌림 판정은 속도 비율이라 그대로 나온다)
	UPROPERTY(EditDefaultsOnly, Category = "Background", meta = (ClampMin = "10", Units = "cm/s"))
	float WalkSpeed = 300.f;

	// 옆모습 카메라: 캐릭터에서 -Y 쪽으로 이만큼 떨어져 +Y를 본다. 화각을 좁혀 원근 왜곡을 줄인다.
	UPROPERTY(EditDefaultsOnly, Category = "Background", meta = (Units = "cm"))
	float CameraDistance = 900.f;

	// 캐릭터 중심 기준 카메라 높이
	UPROPERTY(EditDefaultsOnly, Category = "Background", meta = (Units = "cm"))
	float CameraHeight = 70.f;

	UPROPERTY(EditDefaultsOnly, Category = "Background")
	float CameraPitch = -5.f;

	UPROPERTY(EditDefaultsOnly, Category = "Background", meta = (ClampMin = "10", ClampMax = "120"))
	float CameraFOV = 45.f;

	// 처음 자리로 돌아갈 때 화면을 가리는 시간 (어두워짐 + 밝아짐 각각)
	UPROPERTY(EditDefaultsOnly, Category = "Background", meta = (ClampMin = "0.05", Units = "s"))
	float LoopFadeTime = 0.6f;

private:
	void SetupBackground();
	void UpdateCamera();

	UPROPERTY(Transient)
	TObjectPtr<UMainMenuWidget> MainMenu;

	TWeakObjectPtr<ACharacter> Walker;
	TWeakObjectPtr<ACameraActor> MenuCamera;

	// 끝에 닿아 화면을 가리는 중이면 남은 시간 (0 = 가리지 않음)
	float LoopFadeRemaining = 0.f;
};
