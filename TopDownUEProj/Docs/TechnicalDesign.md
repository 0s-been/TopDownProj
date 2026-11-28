# 기술 설계서

> 단계마다 구현한 내용을 덧붙인다. 상위 방침(Onion 대신 Gameplay Framework를 쓰는 이유, GAS를 쓰지 않는 이유 등)은 `HANDOFF.md` 3·3-1절을 기준으로 하고, 마무리 단계에서 이 문서로 옮긴다.

## 모듈과 폴더
- 게임 모듈은 `TopDownUEProj` 하나만 둔다. 폴더는 기능별로 나눈다: `Character/`, `Combat/`, `Enemy/`, `Item/`, `Game/`, `UI/`
- `Build.cs`에 `PublicIncludePaths.Add(ModuleDirectory)`를 추가했다. 그래서 `#include "Combat/HealthComponent.h"`처럼 모듈 루트를 기준으로 한 경로로 include한다.
  - 이유: UE 5.x는 모듈 루트를 include 경로에 자동으로 넣지 않는다. 그러면 다른 폴더의 헤더를 include할 수 없다.

## 1단계: 핵심 구조

### 클래스 한눈에 보기
| 클래스 | 위치 | 역할 |
|---|---|---|
| `UHealthComponent` | `Combat/` | HP 규칙: 감소, 회복, 무적 시간, 사망 |
| `FDamageReceivedInfo` | `Combat/HealthComponent.h` | 피격 한 번의 정보 (실제 데미지, 위치, 방향, DamageType 클래스, 공격자) |
| `UTopDownDamageType` | `Combat/` | 공격 종류별 타격감 수치 (넉백, 경직, 카메라 쉐이크). 데이터 전용 |
| `ATopDownCharacterBase` | `Character/` | 플레이어와 적의 공통 기반. Abstract. HealthComponent 보유, 사망 시 몸 처리 |
| `ATopDownGameState` | `Game/` | 판 상태: 처치 수, 게임 오버 여부 |
| `ATopDownGameMode` | `Game/` | 규칙: 처치 판정, 게임 오버 판정, 재시작 |

### 데미지 흐름
```
공격자: UGameplayStatics::ApplyPointDamage(대상, 데미지, 방향, Hit, 공격자 컨트롤러, 공격 액터, DamageType 클래스)
  → AActor::TakeDamage (엔진)
  → AActor::OnTakePointDamage (엔진 델리게이트)
  → UHealthComponent::HandleTakePointDamage
       무적 중 / 사망 후 / 데미지 0 이하 → 무시 (연출도 없음)
       HP 감소, 무적 시작
       → OnHealthChanged(새 HP, 최대 HP, -실제 데미지)   : HUD ViewModel
       → OnDamaged(FDamageReceivedInfo)                  : HitReactionComponent, 데미지 넘버
       → HP가 0이면 OnDeath(Killer)                      : 캐릭터(몸 처리), GameMode(규칙)
```

### 설계 판단과 이유
- **HealthComponent가 소유 액터의 `OnTakePointDamage`에 직접 연결된다.** 캐릭터마다 `TakeDamage`를 override해서 전달하는 코드가 필요 없다. `OnTakeAnyDamage`가 아니라 `OnTakePointDamage`를 쓰는 이유는 넉백에 필요한 맞은 방향과 위치가 함께 넘어오기 때문이다. 이 프로젝트의 공격은 모두 `ApplyPointDamage`를 쓴다.
- **`OnDamaged`는 피해가 실제로 들어갔을 때만 호출된다.** 그래서 "무적 시간 중에 들어온 공격은 연출도 무시"하는 규칙이 별도 코드 없이 지켜진다.
- **무적 시간은 타이머 대신 끝나는 시각(`GetTimeSeconds` 기준)을 기록한다.** 상태가 단순해진다. 일시정지 중에는 월드 시간이 멈추므로 무적 시간도 흘러가지 않는다.
- **`InvincibilityDuration` 기본값은 0이다.** 플레이어 BP에서만 값을 준다. 적에게 무적 시간이 있으면 산탄 여러 발 중 첫 발만 들어간다.
- **`FDamageReceivedInfo`는 DamageType을 인스턴스가 아니라 클래스(`TSubclassOf`)로 넘긴다.** `UDamageType`은 CDO로만 쓰이므로 `GetDefault<UTopDownDamageType>(클래스)`로 수치를 읽는다.
- **`UTopDownDamageType`은 데이터만 둔다.** 공격 종류별로 BP 서브클래스를 만들어서(DT_Melee, DT_Shotgun, DT_EnemyProjectile) 코드 수정 없이 타격감을 조정한다. HealthComponent는 이 클래스를 모른다. HP 규칙과 연출은 바뀌는 이유가 다르기 때문이다.
- **`ATopDownCharacterBase`는 회전 방식을 정하지 않는다.** 플레이어는 커서 조준, 적은 AI 포커스로 회전 방식이 다르므로 파생 클래스가 정한다. 사망하면 몸 처리(이동 정지, 캡슐 충돌 끄기)만 하고, 연출은 BP 이벤트 `On Death`에 맡긴다.
- **GameMode가 HealthComponent의 `OnDeath`를 직접 구독한다.** 캐릭터가 GameMode를 찾아가서 알리는 방식보다 결합이 적다. 캐릭터는 게임 규칙을 모르고, GameMode는 캐릭터 클래스가 아니라 HealthComponent만 안다 (`FindComponentByClass`).
  - 플레이어: `SetPlayerDefaults`(폰이 생성될 때 엔진이 호출)에서 구독한다.
  - 적: 스폰한 쪽이 `RegisterEnemy`를 호출한다 (3단계).
- **처치 수는 Killer가 PlayerController일 때만 센다.** 게임 오버 이후의 처치는 세지 않는다.
- **규칙은 GameMode, 상태는 GameState에 둔다.** UI는 GameState를 구독한다.
- **재시작은 현재 레벨을 다시 연다(`OpenLevel`).** 레벨을 새로 로드하면 모든 상태가 초기화되므로 리셋 코드가 필요 없다.

### 다음 단계로 넘긴 것
- `UHitReactionComponent` (히트 플래시, 경직, 넉백, 카메라 쉐이크): 타격감 작업 때 구현한다. 산탄 연출 중복은 "같은 프레임에 들어온 피격을 모아 한 번만 재생"하는 방식으로 처리할 예정이다.
- 적 스폰과 `RegisterEnemy` 호출: 3단계

## 2단계: 플레이어

### 클래스와 에셋
| 이름 | 위치 | 역할 |
|---|---|---|
| `APlayerCharacter` | `Character/` | 몸과 행동: 이동, 조준 회전, 근접 공격, 산탄, 대시. Abstract |
| `ATopDownPlayerController` | `Game/` | Enhanced Input 바인딩, 커서 조준. Abstract |
| `BP_PlayerCharacter` | `Content/Character/` | 수치, 임시 외형(원통 + 정면 표시 큐브), 무적 0.5초 |
| `BP_TopDownPlayerController` | `Content/Game/` | 입력 에셋 지정 |
| `BP_TopDownGameMode` | `Content/Game/` | 폰과 컨트롤러 지정. 프로젝트 기본 GameMode |
| `IA_Move`(Axis2D), `IA_MeleeAttack`, `IA_Shotgun`, `IA_Dash`, `IMC_Default` | `Content/Input/` | WASD(Swizzle/Negate), 좌클릭, 우클릭, 왼쪽 Shift |
| `DT_Melee`, `DT_Shotgun` | `Content/Combat/` | 공격별 타격감 수치 (넉백 250/150, 경직 0.25/0.15, 쉐이크 0.5/0.4) |
| `BP_TestDummy`, `L_PlayerTest` | `Content/Dev/` | 테스트용. 쿡 대상 맵이 아니므로 패키지에 들어가지 않는다 |

### 설계 판단과 이유
- **입력은 컨트롤러, 행동은 캐릭터.** 컨트롤러는 "무엇을 눌렀는가"만 해석하고 캐릭터 함수를 호출한다. 쿨다운과 판정 규칙은 캐릭터가 가진다. 그래서 나중에 AI나 테스트가 같은 행동 함수를 그대로 쓸 수 있다.
- **플레이어 수치는 DataAsset이 아니라 BP 기본값(`EditDefaultsOnly`)에 둔다.** 플레이어는 한 종류뿐이라 DataAsset으로 빼도 재사용할 곳이 없다. 적은 두 종류가 같은 클래스를 공유하므로 3단계에서 DataAsset(`UEnemyData`)을 쓴다. (HANDOFF의 "플레이어 수치도 DataAsset" 계획에서 바꾼 부분)
- **조준은 커서 광선과 캐릭터 높이 수평면의 교차점으로 구한다.** HANDOFF는 `GetHitResultUnderCursor`였지만, 그 방식은 커서가 적이나 벽 위에 있으면 맞은 지점의 높이가 달라져 조준 방향이 흔들린다. 수평면 교차는 충돌 설정과 상관없이 항상 같은 결과를 준다. 회전은 Yaw만 `SetActorRotation`으로 직접 정하고, `bOrientRotationToMovement`와 `bUseControllerRotationYaw`는 끈다.
- **이동은 카메라 Yaw 기준이다.** W는 항상 화면 위쪽이다.
- **근접 공격은 전방 반타원 판정이다** (플레이 테스트 피드백으로 반원에서 변경). 긴 축은 바라보는 방향(= 클릭한 커서 방향)으로 400, 짧은 축은 좌우로 200이다. 조준한 쪽으로 공격이 길게 뻗게 하려는 것이다.
  - 긴 반지름 구로 `OverlapMultiByObjectType(Pawn)` → 대상을 캐릭터 기준 좌표(x 앞, y 오른쪽)로 바꿔 `x ≥ 0` 그리고 `(x/a)² + (y/b)² ≤ 1`로 판정한다.
  - 두 반지름에 대상의 캡슐 반지름을 더한다. 중심점만 보면 몸이 걸쳐 있어도 빗나가기 때문이다.
  - 한 액터가 여러 컴포넌트로 겹쳐도 한 번만 맞도록 중복을 없앤다.
  - 컨트롤러는 입력 처리 **전에** 조준을 갱신한다. 그래야 클릭한 프레임의 커서 방향으로 공격이 나간다.
- **산탄**: 부채꼴을 균등하게 나눈 라인 트레이스 N발(히트스캔). 벽(WorldStatic/Dynamic)에 막히고 Pawn에 맞는다. 데미지는 발마다 준다. 시작점은 캡슐 바깥이다.
- **대시는 `FRootMotionSource_ConstantForce`(Override)로 한다.** `LaunchCharacter`는 캐릭터를 Falling 상태로 만들고, 착지 마찰 때문에 거리가 들쭉날쭉하다. RootMotionSource는 정해진 시간 동안 속도를 덮어쓰므로 거리가 일정하다. 벽 충돌은 CharacterMovement가 평소대로 처리한다. 끝날 때 속도를 걷기 최고 속도로 잘라서 미끄러지지 않게 한다. 대시 중에 사망하면 RootMotionSource를 먼저 제거한다.
- **대시는 속도 곡선으로 급가속·급감속한다** (플레이 테스트 피드백: 등속 대시가 밋밋함, 거리 2배). 거리 600cm, 0.25초.
  - 엔진의 `StrengthOverTime` 곡선을 쓴다. 엔진이 매 프레임 "최고 속도 × 곡선(진행도)"를 적용한다.
  - 기본 곡선 (진행도 → 최고 속도 대비): 0% → 60%, 8% → 100%, 40% → 90%, 65% → 20%, 100% → 0%. 누르자마자 튀어나가고, 뒤쪽에서 확 멈춘다.
  - 입력값은 속도가 아니라 **거리**다. 최고 속도 = 거리 ÷ (시간 × 곡선 넓이)로 계산한다(기본값 약 4,440cm/s). 그래서 곡선 모양을 바꿔도 거리가 유지된다.
  - `DashSpeedCurve`에 커브 에셋을 지정하면 에디터에서 곡선을 다듬을 수 있다. 비워 두면 기본 곡선을 런타임에 만든다. 이 곡선은 `UPROPERTY`로 잡아 GC가 지우지 않게 한다. RootMotionSource는 `TSharedPtr` 구조체라서 그 안의 참조만으로는 추적이 보장되지 않기 때문이다.
  - 곡선 탄젠트는 `RCTM_SmartAuto`를 쓴다. 일반 Auto는 키 사이에서 0 아래로 내려갈 수 있고, 그러면 대시 끝에 뒤로 밀린다.
- **쿨다운은 타이머 대신 "준비되는 월드 시간"을 기록한다.** 무적 시간과 같은 이유다(상태가 단순하고 일시정지와 함께 멈춘다).
- **공격과 대시는 `ETriggerEvent::Started`에 바인딩한다.** 버튼을 누르고 있어도 연사되지 않는다.
- **이펙트와 사운드는 BP 이벤트로 붙인다**: `On Melee Attack(HitCount)`, `On Shotgun Fired(PelletEnds)`, `On Dash(Direction)`. `PelletEnds`는 Niagara 탄 궤적 연출에 쓴다.
- **디버그 표시** `bDrawDebugAttacks`: 이펙트가 없는 동안 판정 범위와 탄 궤적을 화면에 그린다. Shipping에서는 컴파일되지 않는다.
- **메시 컴포넌트는 `NoCollision`이다.** 충돌은 캡슐만 담당한다. 메시에 충돌이 있으면 이동과 공격 판정을 방해한다.

## 자동화 테스트 (`Source/TopDownUEProj/Tests/`)
- 실행 (에디터를 끈 상태):
  ```
  & "D:\Unreal\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<uproject>" -ExecCmds="Automation RunTests TopDown.; Quit" -unattended -nopause -nullrhi -nosplash -NoSound -log -abslog="<로그 경로>"
  ```
  결과는 로그를 UTF-8로 읽어서 `Test Completed`로 검색한다.
- 왜 자동화 테스트인가: PIE에서 MCP로 마우스/키 입력을 흉내 내면 게임 입력까지 전달되지 않았다. 그래서 테스트 월드를 만들고 행동 함수를 직접 호출해서 판정 로직을 검증한다.
- 테스트 월드 구성에서 알게 된 엔진 동작 (테스트를 새로 쓸 때 주의할 것)
  - `APawn::ShouldTakeDamage`는 월드에 Authority GameMode가 없으면 **모든 데미지를 거부한다**.
  - 액터의 `BeginPlay`는 `GameMode::StartPlay` → `WorldSettings::NotifyBeginPlay` 경로로 시작된다.
  - 그래서 테스트 월드는 `UGameInstance::InitializeStandalone` → `SetGameMode` → `InitializeActorsForPlay` → `BeginPlay` 순서로 만든다. 실제 게임이 맵을 열 때와 같은 순서다.
  - CharacterMovement는 컨트롤러가 없는 캐릭터의 이동을 시뮬레이션하지 않는다.
  - 이 테스트 월드에서는 첫 프레임 이후 CharacterMovement의 이동 처리가 돌지 않았다(원인 미확인). 그래서 대시 테스트는 이동 거리가 아니라 루트 모션 설정과 상태/쿨다운까지만 검증한다.

| 테스트 | 검증 내용 |
|---|---|
| `TopDown.Player.MeleeHalfEllipse` | 앞 420은 맞고 500은 안 맞음, 대각선 (250,220)은 타원 밖, 바로 옆은 짧은 축 안, 뒤쪽은 안 맞음, 쿨다운, 조준 회전 |
| `TopDown.Player.ShotgunSpread` | 200cm 거리에서 정확히 3발(18) 명중, 부채꼴 밖은 빗나감 |
| `TopDown.Combat.HealthInvincibilityAndDeath` | 무적 0.5초, 회복 상한과 반환값, 무적 0이면 연속 피격, 사망 시 HP 0 고정·충돌 끔·회복 무시 |
| `TopDown.Player.Dash` | 루트 모션(+X, 0.25초, Override, 속도 곡선), 곡선을 따로 적분한 예상 거리 600±5cm, 곡선이 음수 아님, 출발 직후 빠르고 끝부분 느림, 대시 상태 해제, 쿨다운 |
| `TopDown.Game.KillCountAndGameOver` | 기본 GameMode/GameState 클래스, 플레이어 처치만 +1, 게임 오버 이후 처치 무시 |
| `TopDown.Input.DefaultMappingContext` | IMC의 런타임 매핑(`DefaultKeyMappings`) 7개와 키→액션 연결, IA_Move가 Axis2D, 컨트롤러 BP의 입력 에셋 참조 |

- 입력 테스트를 추가한 이유: 처음에 IMC 매핑을 deprecated 배열 `Mappings`에 넣었다. 그래서 런타임 매핑이 0개였고, 플레이 테스트에서 회전 외의 입력이 모두 동작하지 않았다. 다른 테스트들은 행동 함수를 직접 호출하기 때문에 이 문제를 잡지 못했다.
