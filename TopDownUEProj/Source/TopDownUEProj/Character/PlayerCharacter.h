#pragma once

#include "CoreMinimal.h"
#include "Character/TopDownCharacterBase.h"
#include "PlayerCharacter.generated.h"

class AAreaIndicator;
class AMeshBurst;
class ABladeTornado;
class AShellCasing;
class AShotgunBlast;
class UAudioComponent;
class UUltimateComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class AShotgunPellet;
class UCameraComponent;
class UCurveFloat;
class USoundBase;
class UDamageType;
class USpringArmComponent;
class UWidgetComponent;

// 쿨타임이 있는 플레이어 행동. UI가 쿨타임을 물어볼 때 쓴다.
UENUM(BlueprintType)
enum class EPlayerSkill : uint8
{
	Melee,
	Shotgun,
	Dash,
};

// 좌클릭 공격의 종류. 마지막으로 나간 공격을 테스트와 BP 연출에서 구분할 때 쓴다.
UENUM(BlueprintType)
enum class EMeleeAttackKind : uint8
{
	None,
	// 콤보 1타: 전방 반타원, 한쪽 옆에서 반대쪽으로 벤다
	Combo1,
	// 콤보 2타: 1타와 같은 범위, 반대 방향으로 벤다
	Combo2,
	// 콤보 3타: 주변 원형 회전 베기, 데미지 2배
	Spin,
	// 꾹 눌렀다 떼기: 범위 1.5배, 데미지 2.5배, 넉백 3배, 경직 2배
	Charged,
	// 대시 중 좌클릭: 대시 경로 전체를 벤다
	DashSlash,
};

/**
 * 플레이어 캐릭터: 몸과 행동(이동, 조준 회전, 근접 공격, 산탄, 대시).
 *
 * - 입력은 직접 받지 않는다. ATopDownPlayerController가 입력을 해석해서 이 클래스의 함수를 호출한다.
 *   역할 분담: "무엇을 눌렀는가"는 컨트롤러, "무엇을 하는가"는 캐릭터.
 * - 수치는 EditDefaultsOnly로 노출해서 BP_PlayerCharacter에서 조정한다.
 *   플레이어는 한 종류뿐이라 DataAsset으로 따로 빼도 재사용할 곳이 없다.
 *   그래서 BP 기본값을 데이터로 쓴다. 적은 두 종류가 같은 클래스를 쓰므로 3단계에서 DataAsset을 쓴다.
 * - 이펙트와 사운드는 BP 이벤트(On Melee Attack, On Shotgun Fired, On Dash)에서 붙인다.
 */
UCLASS(Abstract)
class TOPDOWNUEPROJ_API APlayerCharacter : public ATopDownCharacterBase
{
	GENERATED_BODY()

public:
	APlayerCharacter();

	// 월드 좌표를 바라보도록 Yaw만 회전한다. 컨트롤러가 매 프레임 커서 위치로 호출한다.
	void AimAt(const FVector& WorldTarget);

	// 월드 기준 방향으로 이동 입력을 넣는다. Z 성분은 무시된다.
	void Move(const FVector& WorldDirection, float Scale);

	/**
	 * 좌클릭을 눌렀을 때. 대시 중이면 대시 베기를 바로 낸다. 아니면 차징을 시작한다.
	 * 공격은 뗄 때 나간다: 짧게 눌렀으면 콤보 공격, ChargeTime 이상 눌렀으면 차징 공격.
	 */
	void MeleePressed();
	void MeleeReleased();

	// 콤보 공격 한 번 (1타 → 2타 → 3타 회전 베기 → 다시 1타). ComboResetTime 동안 안 때리면 1타부터.
	void MeleeAttack();

	// 차징 공격 (차징이 다 찼을 때 떼면 나간다)
	void ChargedAttack();

	// 대시 중 좌클릭: 이번 대시 경로(시작점 → 대시 거리) 전체를 벤다. 대시 한 번에 한 번. 성공하면 true
	bool DashSlash();

	// 다음에 나갈 콤보 단계 (0 = 1타, 1 = 2타, 2 = 3타). 시간이 지나 초기화될 것도 반영한다.
	UFUNCTION(BlueprintPure, Category = "Attack")
	int32 GetComboIndex() const;

	// 콤보가 이어질 수 있는 남은 시간 비율 (1 = 방금 때림, 0 = 끊김 또는 1타 대기). 발밑 링이 흐려지는 정도로 쓴다.
	UFUNCTION(BlueprintPure, Category = "Attack")
	float GetComboWindowRatio() const;

	// ---- 무기 모델 연출 (판정과 무관, 보여 주기만) ----
	// 자세는 "시간의 함수"로 계산한다. Tick은 그 값을 컴포넌트에 넣기만 한다. 그래서 테스트에서도 같은 값을 확인할 수 있다.

	// 지금 무기가 향하는 월드 Yaw. 휘두르는 동안은 공격한 순간의 방향 기준이라, 커서를 돌려도 판정과 같은 곳을 벤다.
	float GetWeaponWorldYaw() const;

	// 지금 무기가 향하는 각도 (지금 바라보는 방향 기준 Yaw, 오른쪽 +)
	float GetWeaponYaw() const;

	// 샷건 반동 진행도 (0 = 없음, 1 = 최대로 젖혀짐)
	float GetRecoilAlpha() const;

	// 샷건 모델이 보이는 중인지 (보이는 동안 근접 무기는 숨는다)
	bool IsShotgunModelShown() const;

	// 지금 쏠 수 있는 샷건 탄 수 (재장전이 끝났으면 탄창 가득)
	UFUNCTION(BlueprintPure, Category = "Attack")
	int32 GetShotgunAmmo() const;

	// 탄약 아이템: 탄창이 가득하지 않으면 받을 수 있다
	bool CanAcceptShotgunAmmo() const;

	/**
	 * 탄약 아이템으로 탄을 채운다. 재장전 중(탄 0)이면 재장전을 바로 끝내 탄창을 가득 채우고,
	 * 아니면 Count발만큼 채운다(탄창 수를 넘지 않게). 받았으면 true.
	 */
	bool AddShotgunAmmo(int32 Count);

	// 지금 검의 Pitch (차징 중 들어 올림, 내려찍기). 0 = 평소처럼 수평
	float GetWeaponPitch() const;

	// 차징 공격의 남은 파도를 시각에 맞춰 낸다. Tick이 부르고, 테스트에서도 직접 부른다.
	void UpdateChargedWaves();

	// 차징 공격 파도가 아직 남아 있는지
	bool IsChargedWaveActive() const { return ChargedWaveIndex < ChargedWaveCount; }

	// 차징 첫 타 직사각형의 길이와 반폭 (대시 베기 범위 x ChargedFirstScale), 파도마다 커지는 폭
	float GetChargedFirstLength() const { return DashDistance * ChargedFirstScale * ChargedForwardScale; }
	float GetChargedFirstHalfWidth() const { return DashSlashHalfWidth * ChargedFirstScale; }
	float GetChargedRingStep() const { return ChargedRingStep; }

	// 차징 카메라 줌 진행도 (0 = 평소, 1 = 최대로 다가감)
	float GetChargeZoomAlpha() const { return ChargeZoomAlpha; }

	// 차징 알갱이가 보이는 중인지 (모여드는 중 또는 방출 중)
	bool IsChargeMoteVisible() const;

	// 차징 루프음("우우웅")이 나오는 중인지
	bool IsChargeHumActive() const { return bChargeHumActive; }

	// 커서가 가리키는 바닥 지점 (컨트롤러가 매 프레임 넣는다). 캐릭터 방향은 이동 방향을 따르고, 커서는 필살기 방향에만 쓴다.
	void SetCursorTarget(const FVector& WorldPoint) { CursorTarget = WorldPoint; bHasCursorTarget = true; }
	bool GetCursorTarget(FVector& OutPoint) const { OutPoint = CursorTarget; return bHasCursorTarget; }

	// 필살기(R): 게이지가 다 찼으면 커서 방향으로 시작한다
	bool UseUltimate();
	UUltimateComponent* GetUltimate() const { return Ultimate; }

	// 검 축 위치 (필살기 별빛이 칼날로 모일 때 쓴다)
	FVector GetWeaponPivotLocation() const;

	// 대시 베기 데미지가 아직 나뉘어 들어가는 중인지, 몇 번째 틱까지 들어갔는지
	bool IsDashSlashTicking() const { return DashSlashTickIndex < DashSlashTickCount; }
	int32 GetDashSlashTickIndex() const { return DashSlashTickIndex; }
	// 마지막 3타가 만든 칼날 용오름 (테스트용, 사라졌으면 null)
	ABladeTornado* GetLastBladeTornado() const { return LastBladeTornado.Get(); }
	// 마지막 발사의 탄피와 총구 위치 (테스트용)
	AShellCasing* GetLastShellCasing() const { return LastShellCasing.Get(); }
	FVector GetShotgunMuzzleLocation() const;
	// 이번 대시 베기에서 적을 벤 틱 수 (이 틱들에만 "딕" 소리가 난다)
	int32 GetDashSlashTicksWithHit() const { return DashSlashTicksWithHit; }
	void UpdateDashSlashTicks();

	// 달리기 자세: 이동 방향으로 몸이 기운 각도(도), 검을 끌고 있는 정도(0~1), 검 궤적 점 수, 칼끝 위치
	float GetRunLeanAngle() const { return RunLean.Size(); }
	float GetSwordDragAlpha() const { return SwordDragAlpha; }
	int32 GetSwordTrailPointCount() const { return TrailPoints.Num(); }
	FVector GetSwordTipLocation() const;

	/**
	 * 불타는 탄약: Duration초 동안 샷건을 재장전 없이 쏜다(탄이 줄지 않음, 연사 간격은 그대로).
	 * 먹는 순간 탄창을 채우고 재장전을 끝낸다. 이미 불타는 중이면 남은 시간을 다시 Duration으로 채운다.
	 */
	void StartShotgunBurning(float Duration);
	bool IsShotgunBurning() const;
	// 남은 불타는 시간 비율 (1 = 방금 먹음, 0 = 끝)
	float GetShotgunBurnRatio() const;
	bool IsShotgunBurnSoundActive() const { return bBurnSoundActive; }

	UFUNCTION(BlueprintPure, Category = "Attack")
	EMeleeAttackKind GetLastMeleeAttack() const { return LastMeleeAttack; }

	// 좌클릭을 누르고 있는 중인지 (짧은 클릭과 구분하는 ChargeVisibleDelay가 지난 뒤부터 true)
	UFUNCTION(BlueprintPure, Category = "Attack")
	bool IsChargingMelee() const;

	// 차징 진행도 0~1 (1 = 다 참, 떼면 차징 공격)
	UFUNCTION(BlueprintPure, Category = "Attack")
	float GetMeleeChargeRatio() const;

	// 부채꼴 산탄 (탄피 모양 투사체 N발)
	void FireShotgun();

	// 이동 입력 방향으로 짧게 대시한다. 입력이 없으면 바라보는 방향으로 대시한다.
	void Dash();

	UFUNCTION(BlueprintPure, Category = "Dash")
	bool IsDashing() const;

	// 남은 쿨타임(초). 0이면 바로 쓸 수 있다.
	UFUNCTION(BlueprintPure, Category = "Skill")
	float GetSkillCooldownRemaining(EPlayerSkill Skill) const;

	// 전체 쿨타임(초)
	UFUNCTION(BlueprintPure, Category = "Skill")
	float GetSkillCooldownDuration(EPlayerSkill Skill) const;

	// 남은 쿨타임 비율 (1 = 방금 씀, 0 = 준비됨)
	UFUNCTION(BlueprintPure, Category = "Skill")
	float GetSkillCooldownRatio(EPlayerSkill Skill) const;

	/**
	 * 행동(이동, 공격, 대시)을 할 수 있는 상태인지 여부.
	 * 지금은 사망 여부만 확인한다. 타격감 작업 때 경직 상태를 여기에 추가한다.
	 */
	virtual bool CanAct() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void HandleDeath(AController* Killer) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Attack", meta = (DisplayName = "On Melee Attack"))
	void ReceiveMeleeAttack(int32 HitCount);

	// PelletEnds: 각 탄이 날아갈 경로의 끝점(사거리 끝). 실제 판정은 투사체(AShotgunPellet)가 한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Attack", meta = (DisplayName = "On Shotgun Fired"))
	void ReceiveShotgunFired(const TArray<FVector>& PelletEnds);

	UFUNCTION(BlueprintImplementableEvent, Category = "Dash", meta = (DisplayName = "On Dash"))
	void ReceiveDash(FVector Direction);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> TopDownCamera;

	/**
	 * 발밑에 바닥과 나란히 누운 근접 공격 쿨타임 링 (월드 공간 위젯).
	 * 캐릭터가 회전해도 링은 돌지 않도록 절대 회전을 쓴다. 위젯 클래스는 BP에서 지정한다.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UWidgetComponent> MeleeRing;

	/**
	 * 근접 공격 베기 호 (월드 공간 위젯, 절대 회전: 공격할 때 그 공격 방향으로 고정). 크기는 BeginPlay에서 근접 판정 반타원에 맞춘다.
	 * 위젯 클래스는 BP에서 지정한다.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UWidgetComponent> SlashArc;

	/**
	 * 몸 전체를 기울이는 축 (발밑). 샷건 반동 때 이 축이 뒤로 젖혀진다.
	 * BP에서 붙인 몸 메시들은 BeginPlay에서 이 아래로 옮긴다. 캡슐(루트)은 그대로라 판정과 이동에는 영향이 없다.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<USceneComponent> VisualPivot;

	// 근접 무기 회전축 (몸 중심). 콤보 궤적을 따라 Yaw로 돈다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<USceneComponent> WeaponPivot;

	// 근접 무기 모델 (메시는 BP에서 SM_Sword 지정). 회전축의 +X 방향으로 뻗는다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	// 샷건 반동 축 (가슴 앞). Pitch로 총구가 들린다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<USceneComponent> ShotgunPivot;

	// 샷건 모델 (메시는 BP에서 SM_Shotgun 지정). 쏠 때만 보인다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<UStaticMeshComponent> ShotgunMesh;

	/**
	 * 캐릭터 오른쪽의 샷건 탄 표시 (화면 공간 위젯, 위젯 클래스는 BP에서 WBP_ShotgunAmmo).
	 * 캐릭터 중심에 붙이고 Pivot을 왼쪽 밖으로 두어 화면에서 항상 캐릭터 오른쪽에 그린다.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UWidgetComponent> ShotgunAmmoWidget;

	// 차징 알갱이 (작은 빛나는 큐브 여러 개, 메시·머티리얼은 BP에서). 모여들었다가 차징 공격 때 바깥으로 터진다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Weapon")
	TObjectPtr<UInstancedStaticMeshComponent> ChargeMotes;

	// 평소 무기 방향 (정면 기준 오른쪽으로 비스듬히)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (Units = "deg"))
	float WeaponIdleYaw = 40.f;

	// 휘두른 끝에서 잠깐 멈춰 있는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "s"))
	float WeaponHoldTime = 0.06f;

	// 휘두른 뒤 평소 자세로 돌아오는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0.01", Units = "s"))
	float WeaponReturnTime = 0.15f;

	// 샷건 반동: 총구가 들리는 각도(월드 기준 합계)와 몸이 젖혀지는 각도
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Shotgun", meta = (Units = "deg"))
	float RecoilMuzzlePitch = 80.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Shotgun", meta = (Units = "deg"))
	float RecoilBodyPitch = 40.f;

	// 쏘는 순간 확 젖혀지는 시간, 다시 돌아오는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Shotgun", meta = (ClampMin = "0.01", Units = "s"))
	float RecoilKickTime = 0.06f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Shotgun", meta = (ClampMin = "0.01", Units = "s"))
	float RecoilRecoverTime = 0.35f;

	// 샷건 모델이 보이는 시간 (그 뒤 근접 무기로 돌아온다)
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Shotgun", meta = (ClampMin = "0", Units = "s"))
	float ShotgunShowTime = 0.55f;

	// 산탄 한 발 (탄피 모양 투사체). 적에게 맞으면 뒤쪽으로 부채꼴 폭발을 일으킨다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun")
	TSubclassOf<AShotgunPellet> PelletClass;

	// 발사 때 총구에서 피어오르는 연기 (없으면 생략)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun|Effect")
	TSubclassOf<AMeshBurst> MuzzleSmokeClass;

	// 발사 때 총 옆으로 튀어나와 바닥에 떨어지는 탄피 (없으면 생략)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun|Effect")
	TSubclassOf<AShellCasing> ShellCasingClass;

	// 탄피가 튀어나가는 속도: 오른쪽, 위, 뒤 (캐릭터 기준, cm/s). 발마다 조금씩 흩는다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun|Effect")
	FVector ShellEjectVelocity = FVector(-120.f, 260.f, 420.f);

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> MeleeSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ShotgunSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> DashSound;

	// ---- 검 궤적 (콤보 휘두르기, 내려찍기) ----
	// 칼날이 지나간 자리에 작은 발광 큐브를 촘촘히 남기고 SwordTrailLifetime 동안 줄어들며 사라지게 한다.
	// 컴포넌트 하나(InstancedStaticMesh)에 모으므로 프레임마다 액터를 만들지 않는다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> SwordTrail;

	// 궤적은 칼끝에만 남긴다. 처음엔 크고(SwordTrailSize) 빠르게 작아지며(크기 x (1-수명비율)^SwordTrailShrinkPower) 사라진다.
	// 그래서 지금 칼이 있는 쪽은 크고 휘두르기 시작한 쪽은 작아, 궤적이 저절로 그라데이션이 된다.
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Trail", meta = (ClampMin = "0.02", Units = "s"))
	float SwordTrailLifetime = 0.22f;

	// 처음 큐브 크기 = 칼날 길이(SwordTipDistance) x 이 비율. 큐브는 칼끝에서 손잡이 쪽으로 자기 크기만큼 걸쳐 놓인다.
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Trail", meta = (ClampMin = "0.01", ClampMax = "1"))
	float SwordTrailSizeRatio = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Trail", meta = (ClampMin = "0.5"))
	float SwordTrailShrinkPower = 2.f;

	// 바닥에 근접 판정 범위 호(SlashArc)를 그릴지. 검 궤적과 겹쳐서 기본으로 끈다.
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Trail")
	bool bShowSlashArc = false;

	// 검 축(WeaponPivot)에서 칼끝까지 거리. 0이면 시작할 때 검 메시 크기로 계산한다.
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "cm"))
	float SwordTipDistance = 0.f;

	// ---- 달리기 자세 ----
	// 이동 방향으로 몸을 기울이는 최대 각도(최고 속도일 때)와 따라가는 속도
	UPROPERTY(EditDefaultsOnly, Category = "Visual|Run", meta = (ClampMin = "0", Units = "deg"))
	float RunLeanAngle = 7.f;

	UPROPERTY(EditDefaultsOnly, Category = "Visual|Run", meta = (ClampMin = "0.1"))
	float RunLeanInterpSpeed = 8.f;

	// 달릴 때 검을 끄는 방향: 이동 방향 기준 각도 (150 = 뒤쪽 오른편). 칼끝이 바닥에 닿게 자동으로 내린다.
	UPROPERTY(EditDefaultsOnly, Category = "Visual|Run", meta = (Units = "deg"))
	float SwordDragYawOffset = 150.f;

	// 검을 끄는 동안 칼끝에서 튀는 불똥
	UPROPERTY(EditDefaultsOnly, Category = "Visual|Run")
	TSubclassOf<AMeshBurst> DragSparkClass;

	UPROPERTY(EditDefaultsOnly, Category = "Visual|Run", meta = (ClampMin = "0.02", Units = "s"))
	float DragSparkInterval = 0.06f;

	// 공격 뒤 이동 방향으로 다시 돌기 전까지 커서(공격) 방향을 유지하는 시간. 휘두르는 검·판정 방향이 공격 중에 틀어지지 않게.
	UPROPERTY(EditDefaultsOnly, Category = "Visual|Run", meta = (ClampMin = "0", Units = "s"))
	float AttackFacingHoldTime = 0.35f;

	// 필살기 (게이지·진행·연출은 컴포넌트가 가진다)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UUltimateComponent> Ultimate;

	// ---- 대시 베기 (5틱) ----
	// 판정 직사각형 배율 (대시 경로 길이 x 양옆 DashSlashHalfWidth 기준). 차징 첫 타 크기는 기준 값(배율 전)을 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash", meta = (ClampMin = "0.1"))
	float DashSlashRangeScale = 1.25f;

	// DashSlashDamage를 이 횟수로 나눠 DashSlashTickDuration 동안 넣는다 (첫 틱은 즉시)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash", meta = (ClampMin = "1"))
	int32 DashSlashTickCount = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash", meta = (ClampMin = "0.05", Units = "s"))
	float DashSlashTickDuration = 0.5f;

	// 틱마다 나는 짧은 "딕" (5번 이어져 "티디디딕")
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash")
	TObjectPtr<USoundBase> DashSlashTickSound;

	// 대시 경로를 따라 바람을 가르는 선들 (바닥 직사각형 표시 대신)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash")
	TSubclassOf<AMeshBurst> DashSlashLinesClass;

	// 불타는 탄약 효과 중 반복 재생하는 장작 타는 소리 (루프 SoundWave)
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ShotgunBurnLoopSound;

	// 대시 이펙트: 출발할 때 발밑에서 뒤로 튀는 흙먼지, 대시하는 동안 몸 뒤에 짧게 남는 바람 줄기
	UPROPERTY(EditDefaultsOnly, Category = "Dash|Effect")
	TSubclassOf<AMeshBurst> DashDustClass;

	UPROPERTY(EditDefaultsOnly, Category = "Dash|Effect")
	TSubclassOf<AMeshBurst> DashTrailClass;

	// 바람 줄기를 뿌리는 간격
	UPROPERTY(EditDefaultsOnly, Category = "Dash|Effect", meta = (ClampMin = "0.01", Units = "s"))
	float DashTrailInterval = 0.03f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0"))
	float MeleeDamage = 20.f;

	/**
	 * 판정은 전방 반타원이다. 긴 축은 바라보는 방향(= 클릭한 커서 방향), 짧은 축은 좌우다.
	 * 앞으로는 멀리 닿고 옆으로는 좁게 닿게 해서, 조준한 쪽으로 공격이 뻗는 느낌을 준다.
	 */
	// 앞 방향 반지름 (cm). 타원의 긴 반지름.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "cm"))
	float MeleeForwardRadius = 400.f;

	// 좌우 방향 반지름 (cm). 타원의 짧은 반지름.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "cm"))
	float MeleeSideRadius = 200.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee", meta = (ClampMin = "0", Units = "s"))
	float MeleeCooldown = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Melee")
	TSubclassOf<UDamageType> MeleeDamageType;

	// ---- 콤보 ----
	// 이 시간(초) 안에 다음 공격을 하지 않으면 콤보가 1타로 돌아간다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo", meta = (ClampMin = "0", Units = "s"))
	float ComboResetTime = 0.9f;

	// 3타 회전 베기: 플레이어 주변 원의 반지름
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo", meta = (ClampMin = "0", Units = "cm"))
	float SpinRadius = 380.f;

	// 3타 데미지 배율 (1·2타 대비)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo", meta = (ClampMin = "0"))
	float SpinDamageMultiplier = 2.f;

	// 3타 회전 베기 뒤 칼날 용오름 (상승 기류 + 칼날 폭풍). 없으면 회전 베기만 한다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo")
	TSubclassOf<ABladeTornado> BladeTornadoClass;

	// 용오름 반지름 = 회전 베기 반지름 x 이 배율
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo", meta = (ClampMin = "0"))
	float TornadoRadiusScale = 1.5f;

	// 용오름 전체 데미지 = 회전 베기 데미지 x 이 배율 (5틱으로 나눠 들어간다)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo", meta = (ClampMin = "0"))
	float TornadoDamageScale = 1.f;

	// 3타 뒤의 쿨타임. 마무리 뒤에 잠깐 틈을 둬서 콤보에 리듬을 준다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Combo", meta = (ClampMin = "0", Units = "s"))
	float FinisherCooldown = 0.7f;

	// ---- 차징 ----
	// 이 시간(초) 이상 누르고 있다가 떼면 차징 공격
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0.05", Units = "s"))
	float ChargeTime = 0.6f;

	// 짧은 클릭과 구분하는 시간. 이보다 오래 누르고 있어야 차징 표시와 이동 감속이 시작된다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", Units = "s"))
	float ChargeVisibleDelay = 0.15f;

	// 차징 중 이동 속도 배율
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", ClampMax = "1"))
	float ChargeMoveSpeedScale = 0.45f;

	/**
	 * 차징 공격 범위.
	 * - 첫 타: 플레이어 앞에서 조준 방향(커서 쪽)으로 뻗는 직사각형. 크기는 대시 베기 범위(DashDistance x 양옆 DashSlashHalfWidth)의
	 *   ChargedFirstScale배. 대시 베기와 같은 "앞으로 긴 사각형" 감각을 유지하면서 작게 시작하려고 대시 수치에 묶었다.
	 * - 파도: 뒤쪽 변(플레이어 위치)은 그대로 두고, 앞과 양옆으로만 ChargedRingStep씩 커지는 직사각형이 연이어 나온다.
	 *   파도 i는 "i번째 직사각형 - (i-1)번째 직사각형"인 ㄷ자 테두리 띠(앞 + 양옆)만 친다. 띠 안의 적은
	 *   앞 띠면 앞으로, 옆 띠면 옆으로 밀려나 다음 파도의 띠에 다시 맞을 수 있다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0.1"))
	float ChargedFirstScale = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "10", Units = "cm"))
	float ChargedRingStep = 170.f;

	// 시전 방향(앞)으로만 범위를 늘리는 배율. 첫 타 길이와 파도의 앞쪽 증가폭에 곱한다. 좌우 크기는 그대로.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0.1"))
	float ChargedForwardScale = 1.5f;

	// 차징하는 동안 반복 재생하는 낮은 "우우웅" (루프 SoundWave). 차징이 찰수록 음높이가 조금 올라간다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge")
	TObjectPtr<USoundBase> ChargeLoopSound;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0.1"))
	float ChargeLoopPitchStart = 0.85f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0.1"))
	float ChargeLoopPitchFull = 1.15f;

	// 차징 중 검을 머리 위로 드는 각도(Pitch), 내려찍었을 때의 각도
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (Units = "deg"))
	float ChargeRaisePitch = 105.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (Units = "deg"))
	float ChargeSlamPitch = -25.f;
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "1"))
	int32 ChargedWaveCount = 3;

	// 파도 사이 간격. 밀려난 적이 다음 파도 범위로 날아갈 시간을 준다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", Units = "s"))
	float ChargedWaveInterval = 0.24f;

	// 차징 중 카메라가 다가가는 정도 (팔 길이 비율, 0.15 = 15% 가까이)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", ClampMax = "0.9"))
	float ChargeZoomAmount = 0.15f;

	// 차징 알갱이: 개수, 모여드는 시작 반지름, 크기(cm)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0"))
	int32 ChargeMoteCount = 20;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", Units = "cm"))
	float ChargeMoteRadius = 280.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", Units = "cm"))
	float ChargeMoteSize = 9.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge")
	FLinearColor ChargedWaveColor = FLinearColor(1.f, 0.5f, 0.12f);

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0"))
	float ChargedDamageMultiplier = 2.5f;

	// 넉백 3배, 경직 2배는 이 DamageType(DT_MeleeCharged)의 값으로 정한다. 타격감 수치는 DamageType에 모으는 규칙.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge")
	TSubclassOf<UDamageType> ChargedDamageType;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0", Units = "s"))
	float ChargedCooldown = 0.7f;

	// 차징이 다 찼을 때 몸이 빛나는 세기 (M_Character의 Glow)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Charge", meta = (ClampMin = "0"))
	float ChargeFullGlow = 0.6f;

	// ---- 대시 베기 ----
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash", meta = (ClampMin = "0"))
	float DashSlashDamage = 30.f;

	// 대시 경로 양옆으로 닿는 폭 (대상 캡슐 반지름은 따로 더한다)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash", meta = (ClampMin = "0", Units = "cm"))
	float DashSlashHalfWidth = 156.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash")
	TSubclassOf<UDamageType> DashSlashDamageType;

	// 대시 베기 궤적 표시 (바닥 직사각형 섬광)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash")
	TSubclassOf<AAreaIndicator> AreaIndicatorClass;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|DashSlash")
	FLinearColor DashSlashColor = FLinearColor(0.35f, 0.9f, 1.f);

	// ---- 베기 호 색 ----
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Effect")
	FLinearColor ComboArcColor = FLinearColor(1.f, 0.95f, 0.7f);

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Effect")
	FLinearColor SpinArcColor = FLinearColor(1.f, 0.75f, 0.3f);

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Effect")
	FLinearColor ChargedArcColor = FLinearColor(1.f, 0.45f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> SpinSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ChargeReadySound;

	// 차징 공격을 떼는 순간 (첫 파도 + 방출)
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ChargedSound;

	// 둘째·셋째 파도 (충격파 + 지면 붕괴)
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ChargedWaveSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> DashSlashSound;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "1"))
	int32 PelletCount = 7;

	// 한 발당 데미지. 여러 발이 같은 적에 맞으면 데미지는 발마다 들어간다.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0"))
	float PelletDamage = 12.f;

	// 부채꼴 전체 각도 (도)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float ShotgunSpreadAngle = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", Units = "cm"))
	float ShotgunRange = 3000.f;

	// 탄창이 빈 뒤 다시 채워질 때까지의 시간 (재장전)
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", Units = "s"))
	float ShotgunCooldown = 5.f;

	// 한 번 장전에 연달아 쏠 수 있는 수
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "1"))
	int32 ShotgunMagazine = 2;

	// 연속 사격 사이 최소 간격
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", Units = "s"))
	float ShotgunShotInterval = 0.4f;

	// 쏠 때 반동으로 뒤로 밀리는 속도 (cm/s). 약하게.
	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun", meta = (ClampMin = "0", Units = "cm/s"))
	float ShotgunRecoilPush = 500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attack|Shotgun")
	TSubclassOf<UDamageType> ShotgunDamageType;

	/**
	 * 대시 총 이동 거리 (cm). 최고 속도는 이 거리와 속도 곡선에서 자동으로 계산한다.
	 * 곡선 모양을 바꿔도 거리가 그대로 유지되도록, 속도 대신 거리를 입력값으로 둔다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Dash", meta = (ClampMin = "0", Units = "cm"))
	float DashDistance = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Dash", meta = (ClampMin = "0.01", Units = "s"))
	float DashDuration = 0.25f;

	/**
	 * 대시 속도 곡선. X = 대시 진행도(0~1), Y = 최고 속도 대비 비율(0~1).
	 * 비워두면 기본 곡선을 쓴다: 출발부터 높은 속도로 튀어나가서(급가속) 짧게 최고 속도를 유지하고,
	 * 뒤쪽에서 빠르게 멈춘다(급감속). 등속 대시보다 "튀어나갔다 박히는" 느낌이 난다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Dash")
	TObjectPtr<UCurveFloat> DashSpeedCurve;

	UPROPERTY(EditDefaultsOnly, Category = "Dash", meta = (ClampMin = "0", Units = "s"))
	float DashCooldown = 0.6f;

	// 공격 판정 범위와 탄 궤적을 화면에 그린다. 이펙트가 없는 동안 판정을 눈으로 확인하는 용도다. Shipping에서는 동작하지 않는다.
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDrawDebugAttacks = false;

private:
	// 대상에 데미지를 줄 수 있는지 (HealthComponent가 있고 살아 있는지)
	static bool IsDamageableTarget(const AActor* Target);

	// 현재 월드 시간이 쿨다운 끝 시간을 지났는지 확인하고, 지났으면 다음 쿨다운 끝 시간을 기록한다.
	bool TryConsumeCooldown(double& InOutReadyTime, float Cooldown) const;

	/**
	 * 전방 반타원 판정 (긴 반지름 = 앞, 짧은 반지름 = 좌우). 맞은 수를 반환한다.
	 * 콤보 1·2타와 차징 공격이 같은 판정을 쓰고 반지름·데미지·DamageType만 다르다.
	 */
	int32 ApplyEllipseDamage(float ForwardRadius, float SideRadius, float Damage, TSubclassOf<UDamageType> DamageType);

	// 플레이어 주변 원 판정 (3타 회전 베기)
	int32 ApplyCircleDamage(float Radius, float Damage, TSubclassOf<UDamageType> DamageType);

	// 베기 호 연출. 위젯 크기(cm)를 판정 범위에 맞추고, StartFrac에서 Sweep만큼 훑는다.
	void PlaySlashArc(const FVector2D& SizeCm, float StartFrac, float Sweep, bool bReverse, float SweepTime, const FLinearColor& Color);

	void PlayAttackSound(USoundBase* Sound) const;

	// 차징 상태를 버린다 (대시, 사망, 공격이 나갈 때)
	void ResetMeleeCharge();

	// 콤보·차징 공격이 쓴 마지막 근접 쿨타임. UI 링의 비율 계산에 쓴다.
	float CurrentMeleeCooldown = 0.4f;

	int32 ComboIndex = 0;
	double LastComboTime = -100.0;
	EMeleeAttackKind LastMeleeAttack = EMeleeAttackKind::None;

	// 좌클릭을 누른 시각 (누르고 있지 않으면 음수)
	double MeleePressTime = -1.0;
	bool bChargeFullNotified = false;

	// 이번 대시의 시작점과 방향. 대시 베기 판정에 쓴다.
	FVector DashStartLocation = FVector::ZeroVector;
	FVector DashDirection = FVector::ForwardVector;
	bool bDashSlashUsed = false;

	// 무기 휘두르기 상태: From → To 각도로 Duration 동안. 시작 시각이 오래전이면 평소 자세.
	void StartWeaponSwing(float FromYaw, float ToYaw, float Duration);
	void ApplyVisualPose();
	double GetNow() const;

	float SwingFromYaw = 0.f;
	float SwingToYaw = 0.f;
	float SwingDuration = 0.1f;
	double SwingStartTime = -100.0;
	// 휘두르기를 시작한 순간의 캐릭터 Yaw (판정에 쓴 방향)
	float SwingBaseYaw = 0.f;

	// 차징 공격 파도 상태: 떼는 순간의 위치·방향에 고정
	void PerformChargedWave(int32 Index);
	// 마지막으로 차징 공격을 낸 시각 (내려찍기 동작). 차징을 시작한 시각 (들어 올리기 동작)
	double ChargedSlamTime = -100.0;
	int32 ChargedWaveIndex = TNumericLimits<int32>::Max();
	double ChargedWaveStartTime = 0.0;
	FVector ChargedOrigin = FVector::ZeroVector;
	FVector ChargedForward = FVector::ForwardVector;
	TSet<TWeakObjectPtr<AActor>> ChargedHitActors;

	// 차징 연출
	void UpdateChargeVisuals(float DeltaSeconds);
	float ChargeZoomAlpha = 0.f;
	float BaseArmLength = 0.f;
	double ChargeBurstTime = -100.0;

	// 차징 루프음과 대시 바람 줄기
	void UpdateChargeHum();
	void UpdateDashTrail();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChargeHumAudio;

	bool bChargeHumActive = false;
	double NextDashTrailTime = 0.0;

	// 달리기 자세, 검 끌기, 검 궤적
	void UpdateRunPose(float DeltaSeconds);
	void UpdateDragSparks();
	void UpdateSwordTrail();
	bool IsWeaponIdle() const;
	float GetSwordDragPitch() const;

	struct FTrailPoint
	{
		FVector Location = FVector::ZeroVector;
		double BirthTime = 0.0;
		float Size = 10.f;
	};
	TArray<FTrailPoint> TrailPoints;
	FRotator PrevTrailRotation = FRotator::ZeroRotator;
	FVector PrevTrailPivot = FVector::ZeroVector;
	double PrevTrailTime = 0.0;
	bool bTrailHasPrev = false;

	// 공격·스킬을 쓰는 순간 커서 쪽으로 몸을 돌리고, 잠시 그 방향을 유지한다(이동 방향 회전을 잠깐 끔)
	void FaceCursorForAttack();
	void UpdateFacingMode();
	double AttackFacingUntil = -100.0;

	// 커서, 필살기 검 위치 기준, 대시 관통, 대시 베기 틱
	FVector CursorTarget = FVector::ZeroVector;
	bool bHasCursorTarget = false;
	FVector WeaponPivotBaseLocation = FVector::ZeroVector;
	bool bDashPassThrough = false;
	TArray<TWeakObjectPtr<AActor>> DashSlashTargets;
	int32 DashSlashTickIndex = TNumericLimits<int32>::Max();
	double DashSlashStartTime = 0.0;
	int32 DashSlashTicksWithHit = 0;
	TWeakObjectPtr<ABladeTornado> LastBladeTornado;
	TWeakObjectPtr<AShellCasing> LastShellCasing;

	// 발사 연출: 총구 연기 + 탄피
	void SpawnShotgunEffects(const FVector& Forward);

	FVector2D RunLean = FVector2D::ZeroVector;
	float RunSpeedRatio = 0.f;
	float SwordDragAlpha = 0.f;
	float DragMoveYaw = 0.f;
	double NextDragSparkTime = 0.0;

	// 불타는 탄약
	void UpdateShotgunBurnSound();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BurnAudio;

	double ShotgunBurnEndTime = -100.0;
	float ShotgunBurnDuration = 1.f;
	bool bBurnSoundActive = false;
	float MoteClock = 0.f;

	// 샷건 탄창
	int32 ShotgunAmmo = 2;
	double ShotgunNextShotTime = 0.0;
	double ShotgunFireTime = -100.0;
	bool bShotgunShownApplied = true;

	// 쿨다운이 끝나는 월드 시간. 무적 시간과 같은 이유로 타이머 대신 시간을 기록한다.
	double MeleeReadyTime = 0.0;
	double ShotgunReadyTime = 0.0;
	double DashReadyTime = 0.0;

	// 대시가 끝나는 월드 시간
	double DashEndTime = 0.0;

	// DashSpeedCurve가 비어 있을 때 쓰는 기본 곡선. 런타임에 만들고 GC가 지우지 않도록 UPROPERTY로 잡는다.
	// (RootMotionSource는 TSharedPtr로 관리되는 구조체라서 그 안의 곡선 참조만으로는 GC 추적이 보장되지 않는다)
	UPROPERTY(Transient)
	TObjectPtr<UCurveFloat> DefaultDashSpeedCurve;

	// 실제로 쓸 곡선 (DashSpeedCurve 또는 기본 곡선)
	UCurveFloat* GetDashCurve();

	// 곡선 아래 넓이(0~1 구간 평균 속도 비율). 최고 속도 = 거리 / (시간 x 넓이)
	static float ComputeCurveArea(const UCurveFloat* Curve);
};
