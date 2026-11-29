#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UltimateComponent.generated.h"

class AGroundScar;
class AMeshBurst;
class APlayerCharacter;
class AUltimateThrust;
class UAudioComponent;
class UCameraComponent;
class UDamageType;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USoundBase;
class USoundClass;
class USoundMix;
class USpringArmComponent;
class UStaticMesh;

UENUM(BlueprintType)
enum class EUltimatePhase : uint8
{
	Idle,
	// 기 모으기: 옥스 자세, 카메라가 조준 방향으로, 화면이 검 방향 띠만 밝음, 검으로 별빛이 모여든다
	Charging,
	// 찌르기 이후: 진공참 → WindDelay 뒤 풍압 → 원래 상태로
	Released,
};

/**
 * 필살기(R). 처치로 게이지를 채우고, 다 차면 커서 방향으로 1초간 기를 모은 뒤 화면 밖까지 닿는 찌르기와 후속 풍압을 낸다.
 *
 * - 플레이어 캐릭터에 붙는 컴포넌트다. 캐릭터 상속을 늘리지 않고 기능을 조합한다는 프로젝트 규칙을 따른다.
 *   캐릭터는 이 컴포넌트에 "지금 검 자세를 덮어쓸지"만 물어본다.
 * - 진행은 시각의 함수다(Update). Tick과 테스트가 같은 코드를 쓴다.
 * - 연출 담당:
 *   카메라: 스프링 암의 TargetOffset(월드 좌표)을 조준 방향으로 옮긴다. 캐릭터는 조준 반대쪽에 남되 화면 안에 있도록 거리를 제한한다.
 *   화면: 포스트 프로세스 머티리얼(M_PP_UltFocus)을 카메라에 블렌더블로 걸고, 캐릭터에서 검 방향으로 뻗은 가로 띠만 밝게,
 *         나머지는 무채색으로 어둡게 한다(수평 비네트 + 스포트라이트). 띠의 화면 위치·방향은 매 Tick 투영해서 넘긴다.
 *   검으로 모이는 별빛: 이 컴포넌트가 만드는 InstancedStaticMesh 하나(나선 팔 3개로 칼날에 수렴).
 *   효과 액터: 찌르기 AUltimateThrust(광선 + 소닉붐 고리), 풍압 AUltimateThrust(굵은 고리) + AMeshBurst(바람 선).
 * - 판정: 찌르기는 길고 좁은 직선, 풍압은 같은 방향의 넓은 직선. 둘 다 적만 맞는다.
 */
UCLASS(ClassGroup = (TopDown), meta = (BlueprintSpawnableComponent))
class TOPDOWNUEPROJ_API UUltimateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUltimateComponent();

	// 처치 보상: 게이지를 Points만큼 채운다 (다 차면 준비음)
	void AddCharge(float Points);
	float GetChargeRatio() const { return ChargeRequired > 0.f ? FMath::Clamp(Charge / ChargeRequired, 0.f, 1.f) : 1.f; }
	bool IsReady() const { return GetChargeRatio() >= 1.f && Phase == EUltimatePhase::Idle; }

	// 게이지가 찼으면 AimPoint 방향으로 필살기를 시작한다
	bool TryActivate(const FVector& AimPoint);

	// 진행 갱신 (TickComponent가 부르고, 테스트에서도 부른다)
	void Update(float DeltaSeconds);

	bool IsActive() const { return Phase != EUltimatePhase::Idle; }
	EUltimatePhase GetPhase() const { return Phase; }
	// 캐릭터가 움직이거나 다른 행동을 하지 못하는 구간 (기 모으기 ~ 풍압 직후)
	bool LocksActions() const;
	FVector GetAimDirection() const { return AimDirection; }
	float GetPhaseTime() const;

	// 캐릭터의 검 자세 덮어쓰기: 옥스 자세(기 모으기), 찌르며 내지름(찌르기 직후)
	bool OverridesWeaponPose() const;
	float GetWeaponWorldYaw() const;
	float GetWeaponPitch() const;
	// WeaponPivot 기본 위치에 더할 오프셋 (캐릭터 기준 좌표)
	FVector GetWeaponOffset() const;

	// 연출 상태 (테스트용)
	float GetFocusWeight() const { return FocusWeight; }
	FVector GetCameraOffset() const { return CameraOffset; }
	// 카메라 팔 길이 배율 (1 = 평소, 필살기 중 WideArmScale까지)
	float GetArmLengthScale() const { return ArmLengthScale; }
	bool AreMotesVisible() const;
	// 블랙홀 유입 줄기 중 지금 보이는 수
	int32 GetVisibleInfallCount() const { return VisibleInfall; }
	int32 GetLastThrustHits() const { return LastThrustHits; }
	int32 GetLastWindHits() const { return LastWindHits; }
	int32 GetLastAftermathHits() const { return LastAftermathHits; }
	bool HasAftermathHappened() const { return bAftermathDone; }
	// 지금 게임 전체 소리 배율 (1 = 원래, 0 = 무음)
	float GetDuckVolume() const;
	bool HasGlinted() const { return bGlintDone; }
	float GetCurrentBandWidth() const { return CurrentBandWidth; }
	float GetChargeRequired() const { return ChargeRequired; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// 게이지: 처치 점수 합이 이 값이 되면 준비 (적 데이터의 UltimateCharge: 일반 1, 러너 0.5, 엘리트 5)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate", meta = (ClampMin = "0"))
	float ChargeRequired = 25.f;

	// ---- 시간 ----
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Timing", meta = (ClampMin = "0.1", Units = "s"))
	float ChargeTime = 2.f;

	// 찌르기 직전 "파칭": 칼끝이 번쩍이고(GlintEffectClass) "피칭" 소리가 나는 시점 (찌르기 몇 초 전)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Timing", meta = (ClampMin = "0", Units = "s"))
	float GlintLead = 0.12f;

	// 찌르기 뒤 풍압까지
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Timing", meta = (ClampMin = "0", Units = "s"))
	float WindDelay = 0.5f;

	// 후속타(풍압) 뒤 여파까지: 진심 펀치 뒤처럼 엄청난 바람과 충격파가 휩쓸고 지나간다
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Timing", meta = (ClampMin = "0", Units = "s"))
	float AftermathDelay = 0.35f;

	// 여파 뒤 원래 상태로 돌아오는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Timing", meta = (ClampMin = "0", Units = "s"))
	float RecoverTime = 0.6f;

	// ---- 판정 ----
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0", Units = "cm"))
	float ThrustLength = 4500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0", Units = "cm"))
	float ThrustHalfWidth = 90.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0"))
	float ThrustDamage = 150.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage")
	TSubclassOf<UDamageType> ThrustDamageType;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0", Units = "cm"))
	float WindLength = 2600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0", Units = "cm"))
	float WindHalfWidth = 280.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0"))
	float WindDamage = 80.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage")
	TSubclassOf<UDamageType> WindDamageType;

	// 여파: 넓게 휩쓰는 바람 (데미지는 작고 크게 날려 보낸다)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0", Units = "cm"))
	float AftermathLength = 3600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0", Units = "cm"))
	float AftermathHalfWidth = 650.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage", meta = (ClampMin = "0"))
	float AftermathDamage = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Damage")
	TSubclassOf<UDamageType> AftermathDamageType;

	// ---- 카메라 ----
	// 조준 방향으로 옮기는 거리 (캐릭터가 화면 밖으로 나가지 않을 만큼)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0", Units = "cm"))
	float CameraShift = 650.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0.1"))
	float CameraInterpSpeed = 6.f;

	// 와이드: 필살기 동안 카메라를 이만큼 멀리 보내(팔 길이 배율) 위력 범위를 한눈에 보이게 한다
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "1"))
	float WideArmScale = 1.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0.1"))
	float WideInterpSpeed = 3.f;

	// 여파까지 다 끝난 뒤(여파 + CameraHoldAfterAftermath) 카메라 위치·거리가 천천히 돌아오는 속도
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0"))
	float CameraHoldAfterAftermath = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0.1"))
	float CameraReturnSpeed = 1.6f;

	// 기를 모으기 시작하고 이 시간 동안은 커서를 따라 방향을 바꿀 수 있다
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Timing", meta = (ClampMin = "0", Units = "s"))
	float AimAdjustTime = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0"))
	float ThrustShakeScale = 2.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0"))
	float WindShakeScale = 1.8f;

	// 여파의 진동 (가장 세게)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Camera", meta = (ClampMin = "0"))
	float AftermathShakeScale = 4.5f;

	// ---- 화면 연출 (포스트 프로세스) ----
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Focus")
	TObjectPtr<UMaterialInterface> FocusMaterial;

	// 밝게 남기는 띠의 두께 (화면 높이 비율). 기를 모으는 동안 FocusBandStart에서 이 값까지 좁아진다:
	// 화면 외곽부터 칼날 방향의 띠 쪽으로 어둠이 차오르는 진행이 기 모으는 시간과 맞는다.
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Focus", meta = (ClampMin = "0.01", ClampMax = "1"))
	float FocusBandWidth = 0.09f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Focus", meta = (ClampMin = "0.01", ClampMax = "3"))
	float FocusBandStart = 1.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Focus", meta = (ClampMin = "0.1"))
	float FocusInterpSpeed = 7.f;

	// 찌르는 순간 화면 연출을 빠르게 걷어 낸다. 천천히 빠지면 무채색 띠가 남아 회색 줄처럼 보였다(피드백).
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Focus", meta = (ClampMin = "0.1"))
	float FocusFadeOutSpeed = 22.f;

	// ---- 검으로 모이는 별빛 ----
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes")
	TObjectPtr<UStaticMesh> MoteMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes")
	TObjectPtr<UMaterialInterface> MoteMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0"))
	int32 MoteCount = 72;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0", Units = "cm"))
	float MoteRadius = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0", Units = "cm"))
	float MoteSize = 11.f;

	// 별빛 하나가 바깥에서 칼날까지 빨려 드는 시간 (짧을수록 빠르게 소용돌이)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0.1", Units = "s"))
	float MoteCycle = 0.5f;

	/**
	 * 블랙홀 유입: 멀리서 칼날로 빨려 드는 가는 줄기들. 가까워질수록 빨라지고(거리 = 시작 x (1-p)^2) 진행 방향으로 길게 늘어나며,
	 * 끝에서 살짝 휘감긴다. 기가 찰수록 더 많은 줄기가 보인다(개수 x 진행도). 은하수 별빛과 함께 쓴다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes")
	TObjectPtr<UMaterialInterface> InfallMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0"))
	int32 InfallCount = 56;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0", Units = "cm"))
	float InfallRadius = 700.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0.1", Units = "s"))
	float InfallCycle = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "0", Units = "cm"))
	float InfallSize = 6.f;

	// 빨려 드는 속도에 비례해 늘어나는 최대 배율
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Motes", meta = (ClampMin = "1"))
	float InfallStretch = 9.f;

	// ---- 효과 ----
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AUltimateThrust> ThrustEffectClass;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AUltimateThrust> WindEffectClass;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AMeshBurst> WindLinesClass;

	// 여파: 거대한 압력 고리(AUltimateThrust), 화면을 가로지르는 폭풍 선, 날아가는 돌·흙 파편, 파인 바닥 잔상
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AUltimateThrust> AftermathEffectClass;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AMeshBurst> AftermathLinesClass;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AMeshBurst> DebrisClass;

	// 경로를 따라 파편을 터뜨리는 지점 수
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect", meta = (ClampMin = "0"))
	int32 DebrisBursts = 4;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AGroundScar> ScarClass;

	// 찌르기 직전 칼끝의 번쩍임 ("파칭")
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Effect")
	TSubclassOf<AMeshBurst> GlintEffectClass;

	// ---- 진공(소리 줄이기) ----
	// 기를 모을수록 게임 전체 소리를 줄여, 찌르기 직전 DuckSilentLead초 전부터는 무음(진공). 찌르기의 파열음과 함께
	// DuckRestoreTime 동안 원래대로 돌아온다. 필살기 자신의 소리(피칭·파열음·풍압)는 다른 SoundClass(SC_Ultimate)라 줄지 않는다.
	// 비워 두면 프로젝트 기본 SoundClass(Master)를 줄인다.
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundClass> DuckSoundClass;

	// 태풍의 눈: 기를 모으는 동안 소리가 DuckEyeLevel까지 천천히 줄다가, 찌르기 DuckSilentLead초 전에 DuckEyeDropTime 만에 뚝 끊겨 무음이 된다.
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound", meta = (ClampMin = "0", Units = "s"))
	float DuckSilentLead = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound", meta = (ClampMin = "0", ClampMax = "1"))
	float DuckEyeLevel = 0.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound", meta = (ClampMin = "0.01", Units = "s"))
	float DuckEyeDropTime = 0.12f;

	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound", meta = (ClampMin = "0.05", Units = "s"))
	float DuckRestoreTime = 0.8f;

	// 찌르기 직전 "피칭"
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundBase> PingSound;

	// ---- 사운드 ----
	// 게이지가 다 찼을 때 (심장 박동)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundBase> ReadySound;

	// 기 모으기 (1초)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundBase> ChargeSound;

	// 찌르기 (진공참 + 소닉붐)
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundBase> ThrustSound;

	// 후속 풍압
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundBase> WindSound;

	// 여파: 엄청난 파열음 + 진동 + 묵직하고 낮은 바람 충격파
	UPROPERTY(EditDefaultsOnly, Category = "Ultimate|Sound")
	TObjectPtr<USoundBase> AftermathSound;

private:
	void PerformThrust();
	void PerformWind();
	void PerformAftermath();
	bool bAftermathDone = false;
	int32 LastAftermathHits = 0;
	// 시작점에서 AimDirection으로 Length, 양옆 HalfWidth(+대상 반지름) 안의 적에게 데미지. 맞은 수를 돌려준다.
	int32 DamageAlongLine(float Length, float HalfWidth, float Damage, TSubclassOf<UDamageType> DamageType);
	void UpdateCamera(float DeltaSeconds);
	void UpdateFocus(float DeltaSeconds);
	void UpdateMotes();
	void UpdateDuck();
	void PerformGlint();
	FVector GetStrikeOrigin() const;

	UPROPERTY(Transient)
	TObjectPtr<USoundMix> DuckMix;

	UPROPERTY(Transient)
	TObjectPtr<USoundClass> DuckClassResolved;

	bool bDuckPushed = false;
	int32 VisibleInfall = 0;
	bool bGlintDone = false;
	float CurrentBandWidth = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<APlayerCharacter> OwnerPlayer;

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Motes;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> InfallMotes;

	UInstancedStaticMeshComponent* CreateMoteLayer(const TCHAR* Name, UMaterialInterface* Material, int32 Count);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FocusMID;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChargeAudio;

	float Charge = 0.f;
	EUltimatePhase Phase = EUltimatePhase::Idle;
	double StartTime = 0.0;
	FVector AimDirection = FVector::ForwardVector;
	bool bThrustDone = false;
	bool bWindDone = false;
	FVector CameraOffset = FVector::ZeroVector;
	float ArmLengthScale = 1.f;
	float FocusWeight = 0.f;
	int32 LastThrustHits = 0;
	int32 LastWindHits = 0;
};
