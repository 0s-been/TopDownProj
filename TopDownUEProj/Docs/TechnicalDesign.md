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
- **산탄**: 부채꼴을 균등하게 나눈 N발. 처음에는 라인 트레이스(히트스캔)였고, 플레이 테스트 피드백으로 탄피 모양 투사체 + 부채꼴 폭발로 바꿨다(6단계 절 참고). 데미지는 발마다 준다. 시작점은 캡슐 바깥이다.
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

## 3단계: 적 2종 + AI + 스폰

### 클래스와 에셋
| 이름 | 위치 | 역할 |
|---|---|---|
| `UEnemyData` | `Enemy/` | 적 종류별 수치 DataAsset. `AttackType`(Melee/Ranged)으로 공격 방식을 구분 |
| `AEnemyBase` | `Enemy/` | 공통 적. 데이터 적용, 공격 준비 → 판정 → 쿨다운, 사망 시 AI 해제 후 0.5초 뒤 제거. Abstract |
| `AEnemyAIController` | `Enemy/` | 대기/추적/공격 상태 머신. 항상 플레이어에게 포커스 |
| `AProjectile` | `Combat/` | 원거리 적의 탄. Pawn과 Overlap, WorldStatic과 Block. 플레이어 폰만 맞음 |
| `ATopDownGameMode` (추가) | `Game/` | 스폰 테이블(비율), 간격, 최대 수, 원형 띠 스폰, 바닥 확인, 게임 오버 시 중지 |
| `LogTopDown` | `TopDownUEProj.h` | 게임 전용 로그 카테고리 |
| `DA_EnemyMelee`, `DA_EnemyRanged` | `Content/Enemy/` | 아래 수치표 |
| `BP_EnemyMelee`(빨강), `BP_EnemyRanged`(보라) | `Content/Enemy/` | 외형(원통 + 정면 큐브, NoCollision)과 EnemyData 지정 |
| `BP_EnemyProjectile`(주황) | `Content/Combat/` | 탄 외형 |
| `DT_EnemyMelee`, `DT_EnemyProjectile` | `Content/Combat/` | 맞을 때 타격감 (넉백 350/300, 쉐이크 1.0/0.8. 플레이어가 때릴 때보다 크게) |
| `MI_Player/EnemyMelee/EnemyRanged/EnemyProjectile` | 각 폴더 | `BasicShapeMaterial`의 `Color`만 바꾼 인스턴스. 텍스처 없음 |
| `L_Arena` | `Content/Maps/` | 8000×8000 바닥 + 벽 4개(Static). 플레이 테스트용 |

### 적 수치 (초기값)
| 항목 | 근거리 | 원거리 | 근거 |
|---|---|---|---|
| HP | 40 | 30 | 근거리는 근접 공격(20) 2대, 원거리는 산탄 한 번(최대 42)에 잡힘 |
| 이동 속도 | 380 | 300 | 플레이어(600)보다 느려야 도망치며 싸울 수 있음 |
| 사거리 | 150 | 800 | |
| 데미지 | 10 | 8 | 플레이어 HP 100 기준 10번 안팎 |
| 준비 시간 | 0.45초 | 0.6초 | 보고 대시로 피할 수 있는 시간 (텔레그래프) |
| 쿨다운 | 1.2초 | 2.0초 | |
| 탄 속도 | - | 900 | 플레이어 걷기 속도의 1.5배. 옆으로 피할 수 있음 |
| 스폰 | 비율 3 | 비율 1 | 2초 간격, 최대 12마리, 플레이어 주변 900~1300cm |

### 설계 판단과 이유 (HANDOFF에서 바꾼 부분 포함)
- **Behavior Tree 대신 C++ 상태 머신**으로 AI를 만들었다. 이 정도 행동(추적 → 공격)에는 BT가 과하다. MCP로는 BT 그래프를 만들 수 없고(조회만 가능), C++로 두면 `TickBehavior`를 직접 호출해서 테스트할 수 있다.
- **길찾기(NavMesh) 없이 직진**한다. 장애물 없는 아레나라서 길찾기가 필요 없고, NavMesh 빌드와 관리 비용이 없다. 장애물을 넣으면 `MoveToActor`로 바꾼다.
- **근거리/원거리를 파생 클래스가 아니라 DataAsset 값으로 구분**한다. "상속은 `ATopDownCharacterBase` 한 단계까지" 규칙 때문이다. 차이는 공격 처리 함수 하나뿐이다.
- **역할 분담**: AI 컨트롤러는 "언제 무엇을 할지", `AEnemyBase`는 "공격을 어떻게 하는지"(판정, 쿨다운)를 가진다. 플레이어의 컨트롤러/캐릭터 분담과 같다.
- **공격 진행은 "판정 시각"을 기록**하고 `UpdateAttack`에서 확인한다(타이머 미사용). 무적·쿨다운과 같은 방식이다. 판정은 준비 시간이 끝난 시점의 위치로 하므로, 그 사이 플레이어가 빠져나가면 빗나간다.
- **회전**: AI가 플레이어에 포커스를 두고, `bUseControllerDesiredRotation` + `RotationRate 540`으로 부드럽게 돈다. 즉시 회전하면 뒤돌 때 뚝 끊긴다.
- **적의 공격과 탄은 "플레이어가 조종하는 폰"(`IsPlayerControlled`)에만 데미지**를 준다. 적끼리는 서로 맞지 않는다. 플레이어 클래스를 직접 참조하지 않아서 결합이 적다.
- **탄**: 플레이어가 보고 피해야 하므로 히트스캔이 아니라 실제 액터다. Pawn과는 Overlap이다(Block이면 다른 적 몸에 막혀 멈춘다). `SpawnActorDeferred`로 속도와 데미지를 먼저 넣고 BeginPlay를 실행한다. 수치는 `EnemyData` 한 곳에 모은다.
  - `bInitialVelocityInLocalSpace = false`: 기본값(true)이면 엔진이 넣어 준 월드 속도를 로컬 기준으로 다시 회전시켜서 엉뚱한 방향으로 날아간다 (테스트가 잡은 버그).
  - WorldStatic에만 막힌다. WorldDynamic을 막으면 탄끼리(둘 다 WorldDynamic) 서로 Block한다. 그래서 아레나 벽은 Static으로 둔다.
- **스폰 바닥 확인은 WorldStatic + WorldDynamic**을 본다. 엔진 맵 템플릿의 바닥은 Movable(`BlockAllDynamic`)이라 WorldDynamic이다. 처음에 WorldStatic만 봐서 아레나에서 적이 하나도 안 나왔다. 테스트 바닥도 같은 설정으로 바꿨다.
- 스폰 위치는 원형 띠다. 화면 밖에서 걸어 들어오게 하려고 최소 거리를 둔다. 벽을 바닥 바깥 가장자리에 둬서, 바닥 확인만으로 벽 너머 스폰을 막는다.
- 웨이브 시스템은 MVP 범위 밖이라 넣지 않았다.

### PIE 런타임 확인 (MCP로 관찰)
입력 없이도 AI는 움직이므로 실제 게임 루프에서 확인했다.
- 2초 간격 스폰, 바닥 `Floor_0` 위에 정상 생성
- 근거리 적: 스폰 위치에서 플레이어 약 124cm(사거리 150 안)까지 접근 후 정지
- 원거리 적: 약 776cm(사거리 800 안)에서 정지, 플레이어를 바라봄
- 가만히 둔 플레이어 HP 0 → `bGameOver = true`, 스폰 중지, 처치 수 0(적이 죽인 것은 세지 않음)
- 게임 코드 에러·경고 없음

## 4단계: 회복 아이템

### 클래스와 에셋
| 이름 | 위치 | 역할 |
|---|---|---|
| `AHealthPickup` | `Item/` | 플레이어가 닿으면 회복(25) 후 사라짐. 가득 차면 남음. 제자리 회전, 10초 수명. Abstract |
| `ATopDownGameMode` (추가) | `Game/` | 플레이어가 적을 처치하면 15% 확률로 그 자리에 드롭 (`HealthPickupClass`, `PickupDropChance`) |
| `BP_HealthPickup`(초록), `MI_HealthPickup` | `Content/Item/` | 기울인 큐브 외형(NoCollision) |

### 설계 판단과 이유
- **등장 방식은 "처치 시 확률 드롭"**이다. HANDOFF에 정해진 바가 없었다. 처치의 보상으로 회복을 주면 체력이 낮을 때 도망치기보다 싸우게 만든다. 드롭 기준은 처치 수와 같다(플레이어가 죽였을 때만, 게임 오버 뒤 제외). 판정은 GameMode가 한다. 이미 적의 사망을 받고 있고, "언제 아이템을 줄지"는 게임 규칙이기 때문이다.
- **HP가 가득 차면 먹지 않는다.** `UHealthComponent::Heal`이 실제 회복량을 돌려주므로 0이면 소모하지 않는다(1단계에서 이 용도로 반환값을 만들어 뒀다).
- **겹쳐 있는 동안 0.25초마다 다시 확인한다.** 가득 찬 채 아이템 위에 서 있다가 거기서 맞으면 겹침이 새로 시작되지 않아 줍지 못하기 때문이다. 재확인은 "폰이면 누구든" 올라왔을 때 시작한다. 겹침이 빙의보다 먼저 일어날 수 있어서다(아이템 위에서 플레이어가 스폰되면 겹침 순간에는 컨트롤러가 없다 — PIE에서 실제로 겪은 문제). 누가 주울 수 있는지는 `TryPickup`이 판단한다.
- 트리거는 Pawn과만 Overlap한다. 탄이나 공격 판정에 걸리지 않는다.
- 회전은 엔진 `URotatingMovementComponent`로 한다. Tick 코드가 필요 없다.

### PIE 런타임 확인
- 가득 찬 플레이어 위의 아이템은 남고, 회전한다(Yaw −120°).
- 적에게 맞아 HP 90 → 재확인이 아이템을 주워 HP 100 (로그: `회복 아이템 획득: ... +10 (HP 100/100)`. 최대치에서 잘려 +10).
- 수명과 구분하려고 확인할 때만 수명을 0으로 두었고, 끝난 뒤 10초로 되돌렸다.

## 5단계: UI

### 화면 구성 (사용자 요구사항 → 구현)
| 요구 | 구현 |
|---|---|
| 몬스터·캐릭터 머리 위 HP바 | `ATopDownCharacterBase::OverheadHealth`(WidgetComponent, Screen 공간, 80×10) + `WBP_OverheadHealth`(`UOverheadHealthWidget`). 앞쪽 바 + 빨간 지연 바. 사망 시 숨김 |
| 캐릭터 HP 왼쪽 하단 | `WBP_HUD`의 `HealthPanel` (HP 숫자 + 360×26 바 두 겹) |
| 대시·우클릭 쿨타임 오른쪽 하단 (오버워치 스타일) | `WBP_HUD`의 `SkillPanel`. 84×84 원형 아이콘(`MI_SkillShotgun` 주황, `MI_SkillDash` 하늘)이 쿨타임 중 어두워지고 원형으로 다시 차오르며 가운데에 남은 초(1초 미만은 소수 첫째 자리). 아래에 키 라벨 |
| 좌클릭은 캐릭터 주변 링이 채워짐 | `APlayerCharacter::MeleeRing`(WidgetComponent, World 공간, 발밑에 바닥과 나란히, 절대 회전, 지름 160cm) + `WBP_MeleeRing`(`UCooldownRingWidget`). 쿨타임 동안 시계 방향으로 채워지고, 다 차면 0.15초 뒤 숨김 |
| 내가 때림 노랑 / 내가 맞음 빨강, 팝 | `ADamageNumberActor`(Screen 공간 위젯) + `WBP_DamageNumber`(`UDamageNumberWidget`). 0.5배 → 1.6배(0.07초) → 1배(0.2초), 0.8초 동안 위로 떠오르며 0.45초부터 투명해짐. 0.05초 안에 들어온 피해는 합산(산탄) |
| (HANDOFF) 메인 메뉴, 일시정지, 게임 오버, 처치 수 | `WBP_MainMenu`(시작/종료), `WBP_Pause`(계속하기/메인 메뉴/종료), `WBP_GameOver`(처치 수, 다시 시작/메인 메뉴), HUD 위쪽 처치 수 |

### 구조
- **MVVM**: `UHUDViewModel`(`UMVVMViewModelBase`)이 HP, 최대 HP, 비율, 처치 수, 대시/산탄 쿨타임(남은 초, 비율)을 FieldNotify로 가진다. HealthComponent/GameState 델리게이트를 구독하고, 쿨타임은 `ATopDownHUD::Tick`이 넣어 준다.
  - View(`UHUDWidget`)는 `AddFieldValueChangedDelegate`로 구독한다. **에디터 MVVM 바인딩 대신 C++ 구독을 쓰는 이유**: MCP로는 WBP의 MVVM 바인딩 데이터를 편집할 수 없다. 상태/표현 분리는 같다.
  - HP바 지연 감소는 화면 연출이라 View 쪽 `FDelayedBar`(순수 구조체)가 계산한다. 피해 시 빨간 바가 0.4초 머문 뒤 초당 1.5만큼 줄고, 회복은 바로 반영한다.
- 머리 위 HP바, 링, 데미지 숫자는 HANDOFF 방침대로 ViewModel 없이 단순 위젯이다.
- **위젯 동작은 C++ 기반 클래스, 레이아웃은 WBP**. WBP는 이름이 맞는 위젯(BindWidget)만 가지면 된다. 버튼 클릭 연결도 C++(`NativeConstruct`)에서 한다.
- **`ATopDownHUD`**: HUD 위젯과 ViewModel 생성, 일시정지/게임 오버 화면 띄우기. 플레이어 폰이 늦게 생길 수 있어 Tick에서 연결을 확인한다.
- **`ATopDownPlayerController`**: 일시정지(`SetPause` + 게임+UI 입력 모드), 게임 오버(GameState `OnGameOver` 구독 → UI 전용 입력), 메인 메뉴/재시작/종료. 일시정지·게임 오버 중에는 조준 회전을 멈춘다.
- **일시정지 키는 ESC와 P**. PIE에서는 ESC가 플레이를 끝내기 때문이다. Enhanced Input에서 일시정지 중 동작은 바인딩이 아니라 IA 에셋의 `bTriggerWhenPaused`로 정한다.
- **메인 메뉴**: `L_MainMenu` 맵(World Settings의 GameMode = `BP_MainMenuGameMode`, 폰 없음) + `AMainMenuPlayerController`(UI 전용 입력). 시작 버튼 → `L_Arena`.
- **메인 메뉴 배경(걷는 옆모습)**: 컨트롤러가 BeginPlay에서 `BackgroundLevel`(L_Arena)을 `ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr`로 불러와 다 불러올 때까지 기다린다(`FlushLevelStreaming`, 캐릭터가 바닥 위에 서야 하므로). 맵을 복제하지 않고 불러오는 이유: 기본 맵을 고치면 메뉴 배경도 같이 바뀐다. 그래서 `L_MainMenu`에서는 자체 조명·하늘·바닥을 지웠다(겹치지 않게). 고목·풀 배치(`AGroundDecorator`)는 OnConstruction 결과가 맵에 저장돼 있어 그대로 나온다.
  - 걷는 캐릭터: `WalkerClass`(BP_PlayerCharacter)를 `WalkStart`(-3300, 2800)에 스폰해 빙의하고, 매 프레임 +X 입력. `WalkSpeed` 300(게임보다 느리게; 검 끌림·불똥은 최고 속도 대비 비율이라 그대로 나온다). 머리 위 체력바·발밑 링 같은 위젯 컴포넌트는 숨긴다. `WalkEndX`(3300)에 닿으면 `LoopFadeTime`(0.6초) 동안 화면을 검게 가린 뒤 시작 X로 순간 이동하고 다시 밝힌다.
  - 카메라: `bAutoManageActiveCameraTarget = false`(빙의해도 캐릭터의 탑다운 카메라로 넘어가지 않게) + `ACameraActor`를 캐릭터에 붙이고 회전은 절대값. 위치 = 캐릭터 + (0, -900, +70), 회전 (-5, 90, 0), 화각 45(좁혀서 옆모습의 원근 왜곡을 줄임). 처음엔 컨트롤러 Tick에서 따라가게 했더니 이동보다 먼저 돌아 한 프레임씩 뒤처져서 붙였다(PIE에서 캐릭터와 카메라 X가 같아진 것을 확인).
  - 걷는 줄을 북쪽 벽(Y 4000) 가까이로 둔 이유: 캐릭터 뒤로 픽셀 벽과 벽 너머 고목 숲이 배경으로 꽉 차 보인다. 고목은 벽 바깥에만 있어 카메라와 캐릭터 사이를 가리지 않는다.
  - UI(`WBP_MainMenu`): 화면 가장자리 그늘 `M_UIMenuShade`(UI 머티리얼: 위·아래 띠 + 비네트, 캐릭터가 있는 가운데는 밝게), 위쪽 가운데 제목 "어디에도 없는 신"(78, 자간 520, 뼈빛 0.78/0.74/0.68, 아래로 그림자), 그 아래 핏빛 가는 선(`TitleLine` 460x2), 아래쪽 가운데 시작/종료(배경 없는 글자 버튼, 가리키면 검붉은 바탕). 폰트는 엔진 기본(한글은 기본 대체 글꼴)이라 용량이 늘지 않는다.
- **시작 버튼 버그(배경 맵 사본과 이름 충돌)**: `OpenLevel(this, "L_Arena")`처럼 짧은 이름으로 열면, 메뉴 배경으로 불러온 같은 맵의 사본(`/Game/Maps/L_Arena_LevelInstance_N`, 월드 이름은 똑같이 L_Arena)이 메모리에 있어서 그쪽으로 해석됐다. 그 패키지는 디스크에 없으므로 이동이 실패하고 기본 맵(메뉴)으로 되돌아왔다("Travel Failure: Failed to load package"). `StartGame()`이 `/Game/Maps/` 전체 경로로 열도록 고쳤다. 메뉴의 시작/종료는 `LogTopDown`에 남긴다.
- **PIE 확인(메인 메뉴)**: 배경 맵이 로드돼 캐릭터가 바닥(Z 89.6) 위를 +X로 걷고, 카메라 X가 캐릭터와 같음, 끝(3300)을 지나면 시작(-3300) 쪽으로 돌아가 다시 걸음, 끌림 불똥(`BP_DragSpark`)이 생김. 화면 구도는 MCP 캡처로 확인하지 못했다.
- **`M_RadialProgress`**(UI 도메인, 반투명): Custom 노드 하나로 원형 채움을 그린다. 파라미터 `Progress`(채움 0~1, 12시부터 시계 방향), `Inner`/`Outer`(0이면 원, 0.8이면 링), `Dim`(안 채워진 부분 밝기), `Color`. 텍스처가 없어 용량 영향이 거의 없다. 링과 스킬 아이콘이 같이 쓴다.

### 검증하며 고친 것
- `RestartLevel`이 `APlayerController`의 콘솔 명령 UFUNCTION과 이름이 겹쳐 UHT 에러 → `RestartGameLevel`로 변경
- 메인 메뉴의 UI 전용 입력 모드가 포커스를 줄 수 없는 위젯에 포커스를 주려 해서 에러 → `SetIsFocusable(true)`
- MCP로 배열·구조체 프로퍼티를 바꿀 때 "기존 항목을 바꾸면서 크기도 바꾸면" 거부된다. 기존 항목은 읽은 값 그대로 두고 뒤에 추가해야 한다(IMC 매핑, Custom 노드 입력).

### PIE 확인 (MCP Slate 위젯 트리)
- 메인 메뉴 글자(제목, 시작, 종료)가 화면에 떠 있고, "시작" 버튼을 MCP로 클릭하자 `L_Arena`가 로드됨. 메뉴는 UI라서 MCP 클릭이 동작한다(게임 입력과 다름)
- 아레나: 처치 수, 스킬 라벨, 머리 위 HP바(플레이어 + 적)가 떠 있음. 플레이어가 맞자 HP 숫자가 "0 / 100"까지 갱신되고, 사망하자 게임 오버 화면("게임 오버", "처치 수: 0")이 뜸
- 일시정지는 키 입력을 MCP로 흉내 낼 수 없어서 PIE로는 확인하지 못했다. 입력 연결(키 매핑, `bTriggerWhenPaused`, 컨트롤러 연결)은 자동화 테스트로 확인한다.

## 6단계: 사운드·이펙트·타격감

### 클래스와 에셋
| 이름 | 위치 | 역할 |
|---|---|---|
| `UHitReactionComponent` | `Combat/` | 히트 플래시, 경직, 약한 넉백, 카메라 쉐이크, 피격음. 캐릭터 베이스가 보유 |
| `UTopDownHitShake` | `Combat/` | Perlin 패턴 카메라 쉐이크 (0.15초, 위치 3cm·회전 0.4도). 세기는 DamageType 배율 |
| `AShotgunPellet` | `Combat/` | 산탄 한 발. 탄피 모양 투사체(속도 4000, 사거리 3000). 적에게 맞으면 그 지점 뒤쪽으로 부채꼴 폭발 판정 |
| `AShotgunBlast` | `Combat/` | 부채꼴 폭발의 시각 효과: 퍼지는 충격파 평면 + 파편 10개(InstancedStaticMesh). 판정 없음 |
| `USlashArcWidget` | `UI/` | 근접 베기 호. 발밑 월드 위젯이 판정 반타원 크기로 옆 → 앞 → 반대 옆을 0.08초에 훑음 |
| `M_Character` | `Content/Character/` | 캐릭터 공용 머티리얼. `Color`, `HitFlash`(흰색 발광), `Glow`(색 발광). 플레이어·적 MI의 부모 |
| `M_Tracer` | `Content/Combat/` | Unlit 반투명. `Color`, `Opacity`. 폭발 파편에 사용(InstancedStaticMesh 사용 플래그 켬) |
| `M_BlastSector` | `Content/Combat/` | Unlit 반투명, 깊이 테스트 끔. 월드 좌표로 부채꼴을 계산(`Apex`, `Dir`, `Radius`, `CosHalf`, `Expand`, `Opacity`, `Color`) |
| `MI_Shell` | `Content/Combat/` | 탄피(황동색, `M_Character` 자식) |
| `MI_SlashArc`, `WBP_SlashArc`, `BP_ShotgunPellet`, `BP_ShotgunBlast` | `Content/UI`, `Content/Combat` | |
| `SW_*` 11개 | `Content/Audio/` | 효과음 10 + BGM 루프 1 (아래) |

### 타격감 (HANDOFF 3-2)
- HealthComponent의 `OnDamaged`를 구독한다. 무적 시간 중의 공격은 `OnDamaged`가 오지 않으므로 연출도 없다.
- **연출 묶기**: 0.05초 안에 다시 맞으면 연출(플래시, 넉백, 경직, 쉐이크, 사운드)을 건너뛴다. 데미지는 발마다 이미 들어갔다. 산탄 7발이 한 적에 맞아도 연출은 한 번이다. 데미지 숫자 합산과 같은 기준이다.
- **히트 플래시**: 소유 액터의 메시 머티리얼을 다이내믹 인스턴스로 만들어 두고 `HitFlash`를 1 → 0으로 0.1초 동안 내린다. 플래시 중에만 Tick한다. WidgetComponent는 MeshComponent를 상속하지만 제외한다(위젯 렌더링 머티리얼은 엔진이 관리).
- **넉백**: `LaunchCharacter`로 맞은 방향의 XY 평면만 민다. 세기는 DamageType(`DT_Melee` 250, `DT_Shotgun` 150, `DT_EnemyMelee` 350, `DT_EnemyProjectile` 300).
- **경직**: 적만(`bApplyStagger`, 플레이어 BP는 끔 — HANDOFF: 플레이 테스트 후 결정). 경직 중 AI는 대기하고 **준비 중이던 공격을 취소**한다. 먼저 때리면 적의 공격을 끊을 수 있어 선공에 보상이 된다.
- **카메라 쉐이크**: 맞은 쪽이 플레이어면 그 플레이어 화면, 아니면 때린 플레이어 화면. 배율로 "때릴 때(0.4~0.5) < 맞을 때(0.8~1.0)".
- **적 공격 예고**: 준비 시작 시 `Glow`를 켜고 예고음을 낸다. 판정/발사·취소·사망 시 끈다.

### 이펙트 (HANDOFF의 Niagara 대신 메시/머티리얼로)
- 이유: MCP로 Niagara 시스템을 구성하는 것보다 단순하고, 자동화 테스트로 개수·길이를 확인할 수 있다. 파티클 시스템이 없어 셰이더/용량 부담도 적다.
- 산탄: 아래 "산탄 투사체와 부채꼴 폭발" 참고. 처음에는 히트스캔 + 궤적 메시였으나 플레이 테스트 피드백으로 투사체로 바꿨다.
- MCP에 Niagara 도구가 있음을 확인한 뒤에도 폭발 파편은 C++ InstancedStaticMesh로 유지했다. 개수(10)가 적어 드로우콜 1개로 충분하고, 테스트로 확인할 수 있다.
- 근접: `M_RadialProgress`에 `Start` 파라미터를 추가해(`a = frac(각도 - Start)`) 0.25(옆)부터 `Progress` 0 → 0.5로 반원을 훑는다. 위젯 세로축이 캐릭터 앞쪽을 향하게 눕혀 놓았고, 크기를 판정 반타원(좌우 400 × 앞뒤 800)에 맞춰서 "어디까지 닿는지"가 보인다.

### 사운드 (HANDOFF의 MetaSound 대신 합성 WAV)
- 이유: MCP에 MetaSound 그래프 편집 도구가 없다. 대신 C#(PowerShell `Add-Type`)으로 사인파·노이즈·엔벨로프를 합성해 WAV를 만들고 `UnrealEditor-Cmd -run=ImportAssets -importsettings=<json>`으로 가져왔다. "절차적으로 만든다"는 취지는 같다. 합성 스크립트: `Tools/SynthAudio.ps1`.
- 22,050Hz 모노. 효과음은 각 3~17KB, BGM(16초 루프, Am-F-C-G)은 쿡 후 약 144KB.

| 에셋 | 쓰는 곳 |
|---|---|
| `SW_Melee` | 플레이어 근접, 근거리 적 공격 |
| `SW_Shotgun`, `SW_Dash` | 플레이어 산탄, 대시 |
| `SW_HitEnemy`, `SW_HitPlayer` | HitReaction 피격음 |
| `SW_EnemyWindup`, `SW_EnemyShoot`, `SW_EnemyDeath` | 적 공격 예고, 원거리 발사, 사망(플레이어 사망에도) |
| `SW_Pickup`, `SW_UIClick` | 회복 아이템, 메뉴 버튼(UI 사운드라 일시정지 중에도 재생) |
| `SW_BGM_Loop` | 게임(볼륨 0.4, 게임 오버 시 1.5초 페이드아웃), 메인 메뉴 |

### 산탄 투사체와 부채꼴 폭발 (플레이 테스트 피드백 반영)
- 요청: 레이를 쏘던 궤적 그대로 탄피 모양 투사체를 발사, 사거리 3배(1000 → 3000), 적에게 맞으면 피격 지점 뒤로 피자 조각 모양 폭발 판정과 시각 효과.
- **발사**: 방향은 예전 레이와 같다(40도 부채꼴을 7등분). `SpawnActorDeferred`로 데미지·방향·사거리를 넣은 뒤 스폰한다. 사거리는 수명으로 정한다(3000 / 4000 = 0.75초). `AActor::BeginPlay`가 `InitialLifeSpan`으로 수명을 다시 정하므로 `SetLifeSpan`만으로는 안 되고 `InitialLifeSpan`을 바꾼다.
- **충돌**: 적 탄(`AProjectile`)과 같다. Pawn과 Overlap, WorldStatic(벽)과 Block, WorldDynamic은 무시(탄끼리 부딪히지 않고 템플릿 바닥에 걸리지 않게). 맞는 폭이 캡슐 + 탄 반지름 10이라 예전 레이보다 조금 넓다(200cm 앞 대상에 3발 → 5발).
- **폭발 판정**: 맞은 지점을 꼭짓점으로, 진행 방향으로 반지름 350, 반각 30도(합쳐서 60도)의 부채꼴. 구 겹침으로 모은 뒤 각도·거리로 거른다(엔진에 부채꼴 쿼리가 없음). 대상의 캡슐 반지름만큼 여유를 준다. 직접 맞은 적은 제외(한 발로 두 번 맞지 않게). 폭발 데미지 4, DamageType은 산탄과 같다. 판정은 `AShotgunPellet::IsInBlastSector` 하나로 하고 테스트도 이 함수를 쓴다.
- **의도**: 적이 몰려 있을 때 앞의 적을 맞히면 뒤의 적까지 정리된다. 산탄을 "몰려 있을 때 쓰는 기술"로 만들어 근접(단일·근거리)과 역할을 나눈다.
- **시각 효과**: `M_BlastSector`가 판정과 같은 숫자(꼭짓점, 방향, 반지름, cos 반각)로 부채꼴을 그리므로 보이는 범위가 곧 맞는 범위다. 0.12초 동안 바깥으로 퍼지고(앞쪽 테두리가 밝음) 0.35초에 사라진다. 파편 10개가 부채꼴 안쪽으로 튀며 작아진다. 깊이 테스트를 꺼서 적 몸에 가려지지 않는다.
- 수치(`Speed`, `BlastRadius`, `BlastHalfAngle`, `BlastDamage`)는 `BP_ShotgunPellet`에서, 사거리·발당 데미지는 `BP_PlayerCharacter`에서 조정한다. 폭발음은 지금 `SW_EnemyDeath`를 재사용한다.
- 테스트 월드에서는 이동 컴포넌트가 첫 프레임 뒤로 Tick하지 않아서, 테스트는 탄을 비행 속도대로 스윕 이동시킨다(`StepPellets`). 겹침 이벤트로 판정이 일어나는 경로는 실제와 같다.

### 플레이 테스트에서 나온 버그와 원인
| 증상 | 원인 | 수정 |
|---|---|---|
| 게임 시작 시 HUD HP가 0 | PIE에서 HUD가 플레이어보다 먼저 BeginPlay되어, HealthComponent가 체력을 채우기 전 값(0)을 읽고 구독함. 채울 때 알림이 없었음 | `UHealthComponent::BeginPlay`에서 `OnHealthChanged`를 한 번 보냄. PIE 시작 직후 "100 / 100" 확인 |
| 피격 플래시가 안 보임 | 캐릭터 MI들의 부모가 저장 파일에서는 여전히 `BasicShapeMaterial`이었음. MCP `set_parent`는 메모리만 바꾸고 패키지를 dirty로 표시하지 않아 저장이 건너뛰어짐. `HitFlash` 값은 MID에 들어가지만 그 값을 쓰는 머티리얼이 없었음 | `ObjectTools.set_properties`로 `parent`를 써서(dirty 표시됨) 저장. 테스트가 "베이스 머티리얼이 `M_Character`인지"까지 확인 |
| 좌클릭 링이 안 보임 | 위젯이 준비 상태에서 **자기 자신**을 Collapsed로 숨김 → Slate가 숨은 위젯의 NativeTick을 부르지 않아 다시 나타날 수 없음 | 위젯이 아니라 내부 이미지만 숨김(`SlashArcWidget`도 같은 방식으로 정리). 월드 위젯 블렌드를 Transparent로 바꿔 흐린 부분과 페이드가 보이게 함 |

### PIE 확인
- 아레나에서 적이 플레이어를 공격해 사망할 때까지 실행: 게임 코드·머티리얼·사운드·위젯 관련 에러/경고 없음.

## 콘텐츠 추가 1차: 적 2종, 근접 콤보·차징·대시 베기

### 적
- **구조는 그대로**: 새 파생 클래스 없이 `EEnemyAttackType`에 `Brute`를 추가하고 `UEnemyData`에 패턴 수치를 넣었다. 러너는 기존 `Melee` 타입에 데이터와 BP만 새로 만들었다. 상속 한 단계 규칙과 "적 차이는 데이터로" 방침을 지키기 위해서다.
- **패턴 선택은 적이 한다**: AI는 `TryStartAttack(Target)`만 부르고, 어떤 공격을 쓸지(거리, 패턴별 쿨다운)는 `AEnemyBase::ChoosePattern`이 고른다. 선택 규칙이 적 종류의 데이터에 묶여 있어서다. AI는 "공격 중이면 기다리고, 못 쓰면 `GetStopDistance()`까지 다가간다"만 안다.
- **엘리트 돌진**: 기를 모으기 시작할 때 방향을 고정한다(그때의 플레이어 방향). 그래서 바닥 예고를 보고 옆으로 비키면 피할 수 있다. 달리기는 플레이어 대시와 같은 `RootMotionSource_ConstantForce`(시간 = 거리 / 속도). 달리는 동안 매 프레임 몸끼리 닿는 거리(두 캡슐 + `ChargeHitRadius`)를 보고 한 번만 맞힌다. 달리는 동안 슈퍼아머(`IsStaggered` false, `CancelAttack` 무시). 기를 모으는 동안과 달리는 동안 AI가 포커스를 풀어 몸이 돌지 않는다(`ShouldFaceTarget`).
- **엘리트 내려찍기**: 자기 중심 원(`SlamRadius` + 대상 캡슐 반지름). 바깥쪽으로 밀어낸다.
- **경직 저항**: `UHitReactionComponent`에 `StaggerScale`, `KnockbackScale`을 추가했다(엘리트 0.4, 0.25). 경직은 짧지만 0이 아니라서, 기를 모으는 중에 때리면 여전히 끊을 수 있다.
- **바닥 예고 `AAreaIndicator`**: 원/직사각형, 예고(안쪽이 차오름)/섬광(사라짐) 두 모드. `M_AreaIndicator`가 월드 좌표로 모양을 계산하고, 판정 코드와 같은 숫자를 넘긴다(보이는 범위 = 맞는 범위). 엘리트 예고, 내려찍기 충격, 플레이어 대시 베기 궤적이 같은 클래스를 쓴다.
- **스폰 규칙**: `FEnemySpawnEntry`에 `SpawnCooldown`(게임 시작부터 센다), `MaxAlive`(종류별 동시 최대), `GroupSize`(무리)를 추가했다. GameMode가 종류별 살아 있는 수와 다음 스폰 가능 시각을 기록한다. 기존 근거리·원거리 항목은 기본값(제한 없음, 1마리)이라 동작이 그대로다.
- 수치: `DA_EnemyBrute`(HP 220, 속도 250, 돌진 0.5초/2200cm/s/1200cm/20, 내려찍기 0.8초/330cm/25), `DA_EnemyRunner`(HP 18, 속도 560, 준비 0.25초, 데미지 5). 타격감은 `DT_EliteCharge`(넉백 900), `DT_EliteSlam`(넉백 700, 쉐이크 1.6).

### 플레이어 좌클릭
- **입력**: `IA_MeleeAttack`의 `Started` → `MeleePressed`, `Completed`/`Canceled` → `MeleeReleased`. 공격은 뗄 때 나간다. 누른 시간이 `ChargeTime`(0.6초) 이상이면 차징 공격, 아니면 콤보 공격. 짧은 클릭과 구분하려고 `ChargeVisibleDelay`(0.15초)가 지나야 차징 표시와 이동 감속이 시작된다.
- **콤보**: `ComboIndex` 0 → 1 → 2 → 0. 마지막 공격에서 `ComboResetTime`(0.9초)이 지나면 1타로. 1·2타는 같은 반타원 판정(`ApplyEllipseDamage`)이고 베기 호만 반대 방향으로 훑는다. 3타는 원 판정(`ApplyCircleDamage`, 반지름 380, 데미지 2배)이고 호가 한 바퀴 돈다. 3타 뒤 쿨타임 0.7초로 리듬을 준다.
- **차징**: 반타원 반지름 1.5배, 데미지 2.5배. 넉백 3배·경직 2배는 `DT_MeleeCharged`(750, 0.5초)에 둔다(타격감 수치는 DamageType에 모은다는 규칙). 다 차면 `SW_ChargeReady`와 몸 발광(`Glow`). 발밑 링이 차징 진행도를 보여 주고 다 차면 주황색으로 바뀐다. 대시하면 차징을 버린다.
- **대시 베기**: 대시 중 누르는 순간 바로 나간다(대시가 0.25초라 떼기를 기다리면 놓친다). 대시 시작점에서 대시 방향으로 `DashDistance` 선분, 양옆 130cm(+ 대상 캡슐). 대시 한 번에 한 번. 바닥에 하늘색 베인 자국(`AAreaIndicator` 섬광) + `SW_DashSlash`.
- **베기 호**: `USlashArcWidget::Play(Start, Sweep, bReverse, SweepTime, Color)`. 역방향은 호의 끝을 고정하고 시작점을 거꾸로 당긴다. 공격마다 위젯 크기를 판정 범위에 맞춘다(`SetDrawSize`).
- UI 링 비율이 맞도록 `GetSkillCooldownDuration(Melee)`는 마지막에 쓴 쿨타임(0.4 / 0.7)을 돌려준다.

### 에셋과 용량
- 새 에셋: `M_AreaIndicator`, `BP_AreaIndicator`, `DT_MeleeCharged`, `DT_EliteCharge`, `DT_EliteSlam`, `DA_EnemyBrute`, `DA_EnemyRunner`, `MI_EnemyBrute`, `MI_EnemyRunner`, `BP_EnemyBrute`, `BP_EnemyRunner`, 합성 효과음 7개(`SW_SpinSlash`, `SW_ChargeReady`, `SW_ChargedSlash`, `SW_DashSlash`, `SW_EliteWindup`, `SW_EliteCharge`, `SW_EliteSlam`, 합계 약 0.12MB).
- 텍스처·메시 추가 없음(기본 도형). 용량 영향은 1MB 미만으로 예상(패키징으로 다시 재지는 않음).

## 콘텐츠 추가 2차: 발밑 링, 샷건 조정, 무기 모델

### 발밑 링 재사용
- 콤보가 생기며 근접 쿨타임(0.4초) 표시는 의미가 없어졌다. 쿨타임 표시는 없애고 두 가지를 보여 준다:
  - 차징 중: 진행도 한 원(다 차면 주황).
  - 콤보 1·2타 뒤: 3칸 중 친 칸 수. `GetComboWindowRatio()`(콤보가 끊길 때까지 남은 비율)만큼 불투명도가 1 → 0.25로 줄어든다.
  - 플레이어가 "지금 한 번 더 누르면 회전 베기"를 읽을 수 있게 하기 위해서다.
- 칸 나눔은 `M_RadialProgress`에 `Segments`(0이면 끔) 하나만 추가했다(`frac(a × Segments)`의 양 끝을 틈으로 비움). 같은 머티리얼을 쓰는 HUD 스킬 아이콘은 기본값 0이라 영향이 없다.

### 샷건
- 탄 12(2배), 폭발 8(2배), 쿨타임 5초. 한 번 쓰면 오래 기다리는 대신 확실히 정리하는 기술로 바꿨다.
- 소리: `SW_Shotgun`(크랙 + 넓은 폭발 + 깊은 저음, 0.55/0.68/0.76초에 작아지는 탄피 금속음 세 번), `SW_ShotgunBlast`(짧은 크랙 + 낮게 떨어지는 노이즈 + 58→26Hz 저음).
- 폭발음 중복 방지: 한 발사에서 여러 탄이 동시에 맞으면 같은 소리가 겹쳐 지나치게 커진다. 0.05초 안의 폭발음은 하나만 낸다(시각 효과는 맞은 자리마다).

### 무기 모델과 연출
- 모델: 기본 도형(큐브·원기둥·구)을 레벨에 배치하고 `SceneTools.merge_actors`로 합쳐 `SM_Sword`(약 150cm, 손잡이 기준), `SM_Shotgun`(약 155cm)을 만들었다. 색은 `M_Character` 자식 MI(`MI_WeaponBlade/Dark/Wood/Gold`)라서 피격 플래시와 차징 발광을 몸과 같이 받는다. 합친 메시의 피벗은 첫 액터 위치라, 손잡이 위치에 작은 기준 큐브를 첫 번째로 두었다.
- 컴포넌트: `VisualPivot`(발밑, 몸 기울기) ⊃ `WeaponPivot`(몸 중심, Yaw) ⊃ `WeaponMesh`, 그리고 `ShotgunPivot`(가슴 앞, Pitch) ⊃ `ShotgunMesh`. BP에서 붙인 몸 메시는 BeginPlay에서 `VisualPivot` 아래로 옮긴다(월드 위치 유지). 캡슐은 그대로라 이동·판정에 영향이 없다.
- 휘두르기: 베기 호와 같은 방향(호 머티리얼의 각도를 캐릭터 기준으로 풀면 1타는 오른쪽 +90 → 왼쪽 -90). 2타는 반대, 3타는 180 → -180 한 바퀴, 차징 +90 → -90, 대시 베기 +100 → -100. ease-out으로 휘두르고 0.06초 멈춘 뒤 0.15초에 평소 자세(40도)로 돌아온다.
- 샷건: 쏘면 0.55초 동안 검 대신 샷건이 보인다. 반동 진행도는 0.06초에 최대, 0.35초에 걸쳐 복귀. 몸은 40도, 총구는 몸 기울기를 더해 80도까지 들린다(`RecoilBodyPitch`, `RecoilMuzzlePitch`).
- 자세는 시간의 함수(`GetWeaponYaw`, `GetRecoilAlpha`, `IsShotgunModelShown`)로 계산하고 Tick의 `ApplyVisualPose`가 적용만 한다. 테스트 월드처럼 그리지 않는 환경에서도 같은 값을 검증할 수 있다.
- 용량: 메시 2개(약 100KB), MI 4개, 사운드 2개(약 45KB).

### 무기 연출 버그 수정과 검 교체 (플레이 테스트 피드백)
| 증상 | 원인 | 수정 |
|---|---|---|
| 검이 안 움직이고, 샷건 반동이 없고, 쏜 뒤 샷건을 계속 듦 | `ATopDownCharacterBase`가 액터 Tick을 끄는데(이벤트로만 동작) 플레이어가 그대로 물려받아 `Tick`이 한 번도 불리지 않았다. 차징 완료 소리·발광도 같은 이유로 안 나왔다. 테스트는 "시간의 함수" 값만 확인해서 놓쳤다 | 플레이어 생성자에서 Tick을 켬. 테스트가 `bCanEverTick`과 "Tick 뒤 컴포넌트에 실제로 적용됐는지"(무기 축 회전, 샷건 숨김)까지 확인 |
| 공격 직후 커서를 돌리면 판정과 베기 호·검의 방향이 다름 | 판정은 클릭한 순간의 방향인데, 베기 호와 검은 캐릭터에 붙어 있어 커서를 따라 돌았다 | 베기 호와 무기 축을 절대 회전으로 바꾸고, 공격할 때 그 방향(`SwingBaseYaw`)에 고정. 휘두른 뒤에는 지금 바라보는 방향의 평소 자세로 돌아온다. 캐릭터 회전을 잠그는 방법도 있지만 조준 반응성을 지키려고 연출만 고정했다 |

- 검 교체: 소설 『눈물을 마시는 새』에서 케이건 드라카가 쓰는 검 **바라기**를 기본 도형으로 만들었다.
  - 원작 설정: 별철로 만든 쌍신검. 한 손잡이에 두 칼날이 날을 마주 보고 나란히 붙어 있고, 코등이와 손잡이는 각각 약 30cm.
  - 구성: 칼날 120cm 두 개(간격 22cm), 코등이 30cm, 손잡이 30cm, 폼멜, 다이아몬드형 칼끝.
  - 색은 어두운 푸른 강철 `MI_WeaponStarIron`이다.
  - 메시를 `SM_Baragi`로 바꾸고, 참조가 없어진 `SM_Sword`, `MI_WeaponBlade`, `MI_WeaponGold`는 지웠다.

## 아트·사운드 개편: 모델, 쿼드바렐 샷건, 다크 사운드, 픽셀 초원

### 모델 (기본 도형 + `merge_actors`)
- 캐릭터마다 메시 하나로 합쳤다: `SM_Player`, `SM_EnemyMelee`, `SM_EnemyRanged`, `SM_EnemyRunner`, `SM_EnemyBrute`. 첫 부품으로 아주 작은 큐브를 캡슐 중심에 두어 메시 피벗 = 캡슐 중심. 그래서 BP의 `BodyMesh`는 메시만 바꾸고 위치 0, 스케일 1, 머티리얼 덮어쓰기 없음(메시의 슬롯별 MI를 그대로 쓴다).
- 머리와 몸통을 나누고 눈을 머리 앞에 달아, 예전의 "앞쪽 표시 큐브"(`FacingMesh`)는 숨겼다.
- 모든 부품 머티리얼이 `M_Character` 자식이라 피격 플래시와 공격 예고 발광을 몸 전체가 같이 받는다(`HitReactionComponent`가 메시의 모든 슬롯에 MID를 만든다).
- 플레이어 망토는 몸 뒤의 얇은 판(약간 뒤로 기울임)이다. 천 물리를 쓰지 않는다(요청: 망토 느낌만).
- 쿼드바렐 샷건 `SM_QuadShotgun`: 2×2 총열(지름 16cm), 황동 띠 두 줄, 총구 덮개, 나무 손잡이·개머리판, 약 160cm(캐릭터 키 176cm보다 조금 작게, 과장). 바라기는 메시를 바꾸지 않고 `WeaponMesh` 스케일 2로 두 배(약 300cm).

### 사운드 (다크 판타지 스타일로 전면 교체)
- `Tools/SynthAudio.ps1`에 슈뢰더 리버브(콤 4 + 올패스 2), 비배음 금속 울림(`Metal`), 2단 저역 통과 노이즈를 추가했다. 모든 효과음은 잔향을 거친다.
- 방향: 높은 전자음 → 30~140Hz 저음 충격, 무거운 바람, 쇠 울림. 아이템·UI도 밝은 띵동 대신 낮은 종·둔한 두드림.
- 샷건 발사 = 저음 폭발(62→24Hz 쿵 + 어두운 폭발 노이즈) + 짧은 총성 크랙 + 낮은 탄피 금속음 세 번.
- BGM: 16초 루프의 어두운 앰비언트(A1+E2 드론, Am↔F 패드, 8초마다 낮은 종, 바람). 이음매가 없도록 모든 지속음 주파수를 16초에 정수 주기로 맞추고, 잔향·종 여운은 루프 앞으로 접어 넣었다(`Fold`).
- 다시 가져오면 `SW_BGM_Loop`의 `bLooping`이 꺼진다. 가져온 뒤 다시 켠다(`TopDown.Feedback.AssetsWired`가 확인).

### 바닥 (픽셀 초원)
- `M_PixelGround`: 월드 좌표를 12cm 칸으로 끊고(`floor(WP / PixelSize)`), 칸마다 해시로 풀색 3단계 중 하나를 고른다. 흙 무더기는 칸 좌표의 값 노이즈 두 겹(16칸, 5칸 단위)을 문턱값(`DirtAmount`)으로 자른다. 칸 단위라 경계가 계단처럼 픽셀로 보인다. 텍스처 없음.
- `AGroundDecorator`(C++, BP `BP_GroundDecorator`): 잔디 잎(4cm 각기둥, 높이 10~26cm, 진한/밝은 초록)과 야생화(줄기 + 7cm 꽃송이, 흰색·노랑·보라)를 InstancedStaticMesh 5개로 뿌린다. 잎 약 11,000개, 꽃 약 1,300개지만 드로우콜은 5개.
  - 배치는 `OnConstruction`에서 고정 시드로 만든다: 에디터에서 바로 보이고 게임에서도 같다. MCP로 폴리지 툴을 쓸 수 없어서 이 방식을 택했다.
  - 충돌·그림자 없음, 6000cm 밖은 그리지 않음. `M_Character`에 InstancedStaticMesh 사용 플래그를 켰다(쿡 빌드에서 기본 머티리얼로 바뀌지 않게).
- 용량: 메시 6개와 MI 10개, 머티리얼 1개로 1MB 미만. 사운드는 잔향 꼬리로 길어져 합계 약 1.3MB(BGM 약 0.7MB).

## 플레이 피드백: 야외 사운드, 차징 파도, 샷건 2연발

### 사운드 공간감
- 문제: 초원 맵인데 BGM과 효과음이 동굴처럼 울렸다(잔향 Mix 0.3~0.5, Room 0.5~0.85, BGM의 종소리).
- 수정: `Save`에서 소리별 잔향 값에 `OutdoorMix`(0.28)를 곱하고 Room을 0.22로 제한했다. 소리 사이의 상대적인 차이는 유지된다.
- BGM: 종과 긴 잔향을 빼고, 류트풍 튕김(`Pluck`: 배음별 감쇠) 아르페지오 Am-F-C-G + 베이스 퉁김 + 작은 드론 + 바람으로 바꿨다. 잔향 0.18/0.35.
- 합성 스크립트는 새 PowerShell 프로세스로 돌린다. 같은 세션에서 `Add-Type`을 다시 부르면 바뀐 C# 정의가 반영되지 않는다.

### 차징 공격: 파도 3번
- 범위: 앞 400 × 2.25 = 900, 좌우 200 × 3 = 600 (요청: 좌우 2배, 앞 1.5배 — 이전 600/300 대비).
- 떼는 순간의 위치·방향을 고정하고(`ChargedOrigin`, `ChargedForward`), 파도 i(0, 0.12, 0.24초)는 반타원의 (i+1)/3까지 닿는다. 이미 맞은 적은 `ChargedHitActors`로 건너뛰어 한 적은 한 번만 맞는다. 가까운 적부터 차례로 맞으니 파도가 퍼지는 것처럼 보인다.
- 파도 진행은 `UpdateChargedWaves()`(Tick과 테스트가 호출). 파도마다 `AAreaIndicator`의 새 모양 `HalfEllipseBand`(안쪽 비율~바깥의 반타원 띠)가 번쩍이고, 카메라가 울린다(0.5, 0.75, 1.0).
- 차징 연출: 차징 중 카메라 팔 길이 15% 단축(`ChargeZoomAlpha`, 부드럽게 보간). 빛 알갱이 20개(`ChargeMotes`, InstancedStaticMesh, `MI_ChargeMote`)가 황금각 방향에서 몸으로 빨려 들어가고(다 차면 더 빠르게), 떼면 0.35초 동안 바깥으로 터져 나간다.
- 사운드: 떼는 순간 `SW_ChargedSlash`(압력파 + 깊은 쿵 + 첫 균열), 둘째·셋째 파도 `SW_ChargedWave`(쿵 + 무너지는 우르릉 + 흙·돌 부스러기).

### 샷건 2연발
- `ShotgunMagazine`(2)발을 `ShotgunShotInterval`(0.4초) 간격으로 쏘고, 다 쓰면 `ShotgunCooldown`(5초) 재장전. UI 쿨타임은 탄이 남았으면 연사 간격, 비었으면 재장전 시간을 보여 준다.
- 반동 넉백: 쏠 때마다 `LaunchCharacter(-정면 × 500)`(XY만). 맞은 적의 넉백은 그대로(`DT_Shotgun`에서 조정).
- 발사음에 가스 배출(0.22초) → 철컥 두 번(0.32, 0.43초) → 탄피 배출·낙하를 이어 붙였다.

## 플레이 피드백: 샷건 탄 표시를 캐릭터 옆으로, 차징 다단 히트

### 샷건 탄 표시 (`UShotgunAmmoWidget`, `WBP_ShotgunAmmo`)
- HUD 오른쪽 아래의 샷건 슬롯을 지우고(`UHUDWidget`의 산탄 바인딩도 삭제), 대시 아이콘을 84→130으로 키웠다.
- 캐릭터에 `ShotgunAmmoWidget`(UWidgetComponent, **Screen** 공간)을 달았다. 화면 공간이라 카메라 각도와 상관없이 항상 같은 크기로 보인다.
- 캐릭터 오른쪽에 붙이는 방법: 위젯을 캐릭터 중심에 붙이고 Pivot을 (-0.7, 0.5)로 둔다. Pivot X가 음수면 위젯이 붙은 점의 오른쪽에 그려진다. 소켓이나 오프셋을 쓰면 캐릭터가 돌 때 함께 돌기 때문에 이 방법을 택했다.
- 위젯 구성: Overlay > `RingImage`(재장전 진행 링, `MI_AmmoRing`) + 탄 2개. 위젯은 `Player->GetShotgunAmmo()`와 재장전 비율만 읽어 색과 링을 바꾼다(로직 없음).

### 차징 다단 히트
- 파도마다 범위 안의 대상을 **모두** 친다(이전: 한 적은 한 번만). `ChargedHitActors`는 "이번 파도에서 이미 친 대상"만 막는다.
- 파도 간격 0.12 → 0.24초. 첫 타·파도 사운드에 돌이 깨지는 소리(`Add-StoneBreak`)를 더했다.

## 플레이 피드백: 내려찍기 차징, 포격형 엘리트, 탄약 아이템

### 샷건 탄 표시 다듬기
- 크기 0.75배: 위젯 88→66, 링 88→66, 탄 15×32 → 몸통 9×14 + 밑동 9×4. 위치 z 75로 조금 위.
- 탄은 VerticalBox(`ShellN`) > `ShellImageN`(빨강) + `ShellBaseN`(노랑, `BindWidgetOptional`). 쓴 탄은 둘 다 어둡게. 산탄 탄피처럼 보이게 하기 위한 요청이다. `Optional`로 둔 이유는 띠가 없는 레이아웃으로 바꿔도 위젯이 깨지지 않게 하려는 것이다.

### 차징 공격: 내려찍기와 직사각형 구간
- 모션: 차징 중 검이 머리 위로 올라가고(`ChargeRaisePitch` 105도, 0.2초), 떼면 0.08초 만에 바닥으로 내리찍어(`ChargeSlamPitch` -25도) 0.3초 박혀 있다가 0.22초에 걸쳐 돌아온다. 모두 시간의 함수(`GetWeaponPitch()`)라 Tick과 테스트가 같은 값을 본다. 차징·내려찍기 동안 검의 수평 방향은 공격 방향(월드 고정)이다.
- 범위: 이전의 반타원 파도 대신 정면 직사각형(`ChargedLength` 900 × `ChargedHalfWidth` ±220)을 `ChargedWaveCount`(3)구간으로 나눈다. 파도 i는 구간 [i·300, (i+1)·300]만 친다(대상 캡슐 반지름만큼 여유). 맞은 적은 공격 방향으로 밀리므로 다음 구간에서 다시 맞을 수 있다. "스킬 방향으로 직사각형 범위가 생기고 그 범위를 기준으로 파도"라는 요청을 판정과 연출이 같은 모양이 되도록 옮긴 것이다.
- 연출: 구간마다 `AAreaIndicator::ShowRect` 섬광 + `AShotgunBlast`(`ChargedBlastClass` = `BP_ShotgunBlast`)를 구간 시작점에서 구간 길이만큼 쏘아 충격파·파편이 앞으로 튀게 했다. 새 이펙트 에셋 없이 기존 것을 재사용해 용량이 늘지 않는다.
- 대시해도 차징이 유지된다(`Dash()`가 `ResetMeleeCharge`를 부르지 않음). 대시로 자리를 잡고 내리찍는 운용을 위해서다.
- 사운드: `SW_ChargeReady` 상승하는 하이톤 핑 2겹 + 반짝임. `SW_ChargedSlash` 낮은 비배음 쇠 울림(92/177Hz) + 쿵 + 흙 몸통 + 흙 파편. `SW_ChargedWave` 짧은 펑 + 터지는 공기 + 흙 파편 12개(`Add-DirtScatter`: 낮게 걸러진 짧은 노이즈를 점점 작게 흩뿌림).

### 대시 베기
- 판정 폭 `DashSlashHalfWidth` 130 → 156(1.2배). 사운드 `SW_DashSlash`는 쇳소리를 빼고 좁은 대역 바람이 밝아졌다 빠지는 "쉭" + 가는 휘파람.

### 포격형 엘리트 (`EEnemyAttackType::Artillery`)
- 새 적 클래스를 만들지 않고 `AEnemyBase`의 패턴으로 넣었다(`Mortar`, `Sprinkler`, `Laser`). 기존 엘리트와 같은 구조(데이터로 종류 구분, 상속 한 단계 규칙)를 지키기 위해서다.
- 패턴 선택: `ArtilleryRange`(1700) 안이면 **돌아가며** 쓴다(`ArtilleryCursor`: 다음 차례부터 쿨다운이 끝난 첫 패턴). 거리로 고르는 Brute와 달리, 멀리서 쏘는 적은 거리로 나눌 이유가 없고 같은 패턴만 반복하면 단조롭기 때문이다. 멈추는 거리는 `AttackRange`(1100).
- **곡사 포탄** `AMortarShell`(Combat/): 물리 대신 시간으로 위치를 정한다(직선 보간 + 높이 `4h·t(1-t)`). 비행 시간과 착탄 지점이 정확히 정해지므로 바닥 원 예고(`ShowCircle`, Telegraph)를 비행 시간과 딱 맞출 수 있다. 날아가는 동안은 충돌이 없고, 떨어지는 순간 원 안의 플레이어에게 한 번 데미지. 첫 발은 대상 발밑, 나머지는 `MortarSpread` 안 무작위이고 0.15초씩 늦게 떨어진다.
- **스프링클러**: `bSprinkling` 동안 `SprinklerFireInterval`마다 `SprinklerStreams`줄기 탄(`ProjectileClass` 재사용)을 쏘고 각도를 `TurnRate × Interval`만큼 돌린다. 발사 시각을 누적해 두고 밀린 만큼 한꺼번에 처리해서 프레임이 떨어져도 탄 수가 같다. 경직(`CancelAttack`)으로 끊을 수 있다 — 파고들어 때리는 것이 답이 되도록.
- **레이저**: 준비 시작 때 방향을 고정하고(`ShouldFaceTarget`이 false) `ShowRect` 예고. 다 차면 선(길이 1900, 폭 ±45 + 대상 반지름) 위의 플레이어에게 데미지, 넓은 섬광 + 가는 심지 섬광 두 겹으로 빔처럼 보이게 했다.
- 에셋: `DA_EnemyArtillery`, `BP_EnemyArtillery`(BP_EnemyRanged 복제, 캡슐 48/100), `SM_EnemyArtillery`(기본 도형 병합), `MI_EnemyArtillery`, `BP_MortarShell`(구 + `MI_EyeGlow`), 사운드 5개. 스폰 테이블에 쿨다운 28초·동시 1마리로 추가.

### 아이템: 공통 베이스, 자석, 외곽선, 탄약
- `APickupBase`(Abstract)를 새로 두고 `AHealthPickup`, `AAmmoPickup`이 상속한다. 둥둥 뜨기·자석·외곽선·수명·겹침 재확인은 공통이고, 아이템별로 다른 것은 `CanApplyTo`/`ApplyTo` 두 함수뿐이다. 상속 한 단계 규칙은 캐릭터 계층에 대한 것이고, 아이템 두 종류가 같은 동작을 중복 구현하지 않게 하려고 베이스를 두었다.
- 둥둥: `FloatRoot`를 `BobHeight`(12) × sin으로 올렸다 내린다(`BobPeriod` 1.4초). 회전은 `Rotator`가 `FloatRoot`만 돌려서 트리거(루트)는 그대로다.
- 자석: `MagnetRadius`(320) 안이고 **먹을 수 있을 때만**(`CanApplyTo`) 플레이어 쪽으로 가속(`MagnetStartSpeed` 300, `MagnetAcceleration` 2400)하고, `CollectDistance`(70) 안이면 먹는다. 먹지 못하는 아이템(HP 가득, 탄 가득)이 따라다니며 길을 막지 않게 하기 위한 조건이다.
- 외곽선: inverted hull. `OutlineMesh`가 `ItemMesh`와 같은 메시를 `OutlineScale`(1.1)배로 그리고, `M_Outline`(Unlit, Masked, 양면, OpacityMask = 1 - TwoSidedSign → 뒷면만 남음)으로 검은 테두리를 만든다. 포스트 프로세스 외곽선보다 싸고 아이템에만 적용된다.
- 모양: `SM_Potion`(둥근 유리 몸통 `M_Glass` 반투명 + 프레넬, 안의 빨간 약 `MI_PotionLiquid` 약한 발광, 목, 코르크), `SM_AmmoPickup`(빨간 탄 `MI_ShellRed` 2발 + 황동 밑동). 예전 `BP_HealthPickup`의 SCS 큐브(`VisualMesh`)는 숨겼다.
- 탄약 규칙 `APlayerCharacter::AddShotgunAmmo`: 0발(재장전 중)이면 재장전을 끝내고 탄창을 가득 채운다. 아니면 +1(상한 2). 2발이면 `CanAcceptShotgunAmmo()`가 false라 먹지 않는다.
- 드롭: 회복약 확률(15%)이 안 나왔을 때만 탄약 확률(`AmmoDropChance` 15%)을 굴린다. 한 적이 두 개를 떨어뜨리지 않게 하기 위해서다.

### 에셋과 용량 (이 라운드)
- 새 메시 3개(기본 도형 병합, 각 수십 KB), 머티리얼 2 + MI 3, 사운드 6개 추가(16bit 모노). 새 에셋 18개 합계 약 537KB(uasset 기준)로 패키지 용량(500MB 한도) 영향은 무시할 수준이다.

## 플레이 피드백: 차징 사각 파도, 밸런스, 벽 너머 숲, 숲 BGM

### 차징 공격: 첫 타 + 사각 테두리 파도
- 요청: "플레이어 앞에서 커서 쪽으로 대시 베기 범위 0.75배의 첫 판정, 이후 그 직사각형을 중심으로 더 큰 직사각형이 테두리 방식으로 파도친다." 이전 라운드의 "직사각형을 3구간으로 나눠 앞으로 파도"는 요청을 잘못 해석한 것이라 다시 만들었다.
- 첫 타(파도 0): 플레이어 위치에서 공격 방향(캐릭터가 커서를 바라보는 방향)으로 길이 `DashDistance x ChargedFirstScale`(600 x 0.75 = 450), 반폭 `DashSlashHalfWidth x ChargedFirstScale`(156 x 0.75 = 117). 대시 수치에 묶은 이유: 요청이 "대시 공격 판정 범위의 0.75배"라서, 대시 베기를 조정하면 차징 첫 타도 같이 따라가게 했다.
- 파도 i(1, 2): 첫 직사각형 중심(앞 225)에서 사방으로 `ChargedRingStep`(170) x i만큼 큰 직사각형. 판정은 테두리 띠만: 몸이 바깥 직사각형에 걸치고(반지름 여유), 몸 전체가 안쪽(i-1번째) 직사각형 안에 있지 않을 때. 그래서 사각형이 커지면서 플레이어 옆과 뒤까지 퍼진다.
- 밀어내기: 첫 타는 앞으로, 파도는 중심에서 바깥으로. 맞은 적이 다음 파도의 띠로 날아가 연속으로 맞을 수 있다.
- 표시: `AAreaIndicator`의 반타원 띠(`HalfEllipseBand`, 더는 안 씀)를 **`RectBand`**(사각 테두리 띠)로 바꿨다. `M_AreaIndicator`의 Shape 2 분기: Origin = 중심, Length/HalfWidth = 바깥 반길이/반폭, Radius = 띠 두께. 판정과 같은 숫자를 넘기므로 보이는 띠 = 맞는 띠다.
- 폭발 효과: 첫 타는 발밑에서 앞으로, 파도는 안쪽 직사각형 네 변 가운데에서 바깥으로 4개(`AShotgunBlast` 재사용).

### 밸런스
- 적 HP 약 2.5배: 근거리 40→100, 원거리 30→70, 러너 18→40, 엘리트 220→550, 포격형 160→400. 차징 한 방(50)에 죽지 않아 첫 타 → 파도 연속 타격이 보이고, 근거리 적은 콤보 1세트(20+20+40)로도 안 죽어 위협이 남는다. 데미지 쪽이 아니라 HP를 올린 이유: 플레이어 공격 수치(콤보·차징·산탄 비율)는 손맛 조정이 끝난 상태라 건드리지 않았다.
- 회복약 드롭 15% → 7.5% (`PickupDropChance`, C++ 기본값과 `BP_TopDownGameMode` 둘 다). 탄약 15%는 그대로.
- 회복음 `SW_Pickup`: 낮은 종 → 전형적인 회복음(장조 아르페지오 C6-E6-G6-C7 오르골 + 차오르는 상승음 + 반짝이). 합성기에 `Bell`(정수배 부분음 종) 목소리를 추가했다.

### 벽 너머 숲 (착시)
- 목표: 흰 벽 대신 "맵이 계속 이어지는데 숲이 막고 있다"처럼 보이게. 충돌은 그대로 두고 보이는 것만 바꿨다.
- 벽 4개(`StaticMeshActor_1~4`): `bVisible`/`bHiddenInGame` 끔, 그림자 끔. 충돌(BlockAll)은 유지.
- `AGroundDecorator`에 벽 너머 장식을 넣었다(한 액터, 고정 시드):
  - `OuterGround`: 아레나 바닥과 같은 `M_PixelGround`의 큰 평면(바깥 범위 + 여유)을 2.5cm 아래에 깐다. 머티리얼이 월드 좌표로 칸을 나누므로 이음매가 없다. **충돌 없음**: 적 스폰이 바닥 트레이스로 자리를 고르기 때문에, 벽 밖 바닥에 충돌이 있으면 벽 너머에 적이 생길 수 있다. 레벨에 평면 액터를 두는 방법도 해 봤는데 MCP로 바꾼 충돌 프로필이 적용되지 않아(트레이스에 계속 잡힘) C++ 컴포넌트로 옮겼다.
  - 덤불 울타리 `HedgeDark`/`HedgeLight`: 벽선을 따라 85cm마다 3줄(안쪽 낮게 ~ 바깥 높게)의 복셀 블록 + 꼭대기 밝은 잎 뭉치. 안쪽 줄도 벽 안쪽 면(4000)보다 바깥에 놓여 플레이어와 겹치지 않는다.
  - 고목 `Trees`(`SM_PixelTree`: 굵은 줄기·뿌리·가지 + 층진 잎 블록, 높이 약 7.5m): 벽선에서 450 이상, 서로 420 이상 떨어지게 150그루. 그림자를 켜서 울타리 너머 바닥에 숲 그늘이 진다.
  - 바깥 잔디·꽃: 벽 바깥 ~ `OuterExtent`(7000)에도 같은 잔디와 꽃을 뿌린다.
- 주의: 레벨에 놓인 `BP_GroundDecorator_C_0`는 새 컴포넌트의 메시를 BP 기본값에서 받지 못해(None으로 직렬화), 인스턴스에도 직접 지정했다.

### 플레이어 머리 위 HP바 테두리
- `WBP_OverheadHealth`를 복제한 `WBP_OverheadHealthPlayer`: 바 두 개에 2px 여백, 맨 위에 `Outline` 이미지(Draw As = RoundedBox, 채움 투명, 외곽선 검정 2px). 적은 기존 위젯 그대로 — 플레이어만 눈에 띄게 하려는 요청이라서다. 플레이어 `OverheadHealth` 크기 80x10 → 84x14.

### BGM: 숲속 빈터 (참고: 라테일 '고목나무 숲')
- 참고곡: 라테일 '고목나무 숲' BGM은 DINY의 「少女心」(2:17). 공식 소개에 따르면 기존 산림 음악보다 휴식 같은 느낌으로 차분하고 귀엽게 만든 곡이다. 멜로디를 옮기지 않고 그 분위기만 따른 새 곡을 합성했다.
- F장조, 96BPM, 8마디(F - C/E - Dm - Bb - F - C - Bb - C7) = 20초 루프.
- 악기: 오르골 주선율(`Bell`, 한 옥타브 위 겹침), 플루트(`Soft`: 비브라토·숨소리, 앞 4마디 긴 음 → 뒤 4마디 한 옥타브 아래로 따라 부름), 통기타풍 8분음 아르페지오(`Pluck`), 둥근 베이스, 옅은 현악 패드, 가벼운 킥·림·셰이커, 새소리. 잔향 0.22/0.4.
- 다시 가져오면 `bLooping`이 꺼지므로 `SW_BGM_Loop`에 다시 켰다.

### 에셋과 용량 (이 라운드)
- 새 에셋: `SM_PixelTree` 35KB, MI 4개 각 8KB, `WBP_OverheadHealthPlayer` 30KB. BGM 558KB(16초 → 20초), 회복음 47KB. 레벨은 장식 인스턴스가 늘어 3.2MB. 합계 1MB 미만 증가로 한도 영향은 없다.

## 플레이 피드백: 파도 방향, 차징 루프음, 휘청·피격 이펙트, 대시 이펙트

### 차징 파도: 앞과 옆으로만
- 파도 i의 직사각형은 뒤쪽 변을 플레이어(떼는 순간 위치)에 고정하고 앞으로 `첫 길이 + Step x i`, 양옆으로 `첫 반폭 + Step x i`. 판정 띠는 ㄷ자(앞 띠 + 양옆 띠): 몸이 바깥 직사각형에 걸치고, 앞 띠(앞쪽 거리 > 안쪽 길이 - 반지름)이거나 옆으로 안쪽 반폭을 벗어나 있을 때. 플레이어 뒤는 맞지 않는다.
- 밀어내기: 첫 타와 앞 띠는 앞으로, 옆 띠는 그쪽 옆으로.
- `ShowRectBand`도 같은 모양으로 바꿨다(Start = 뒤 변, Length, HalfWidth, Thickness). `M_AreaIndicator` Shape 2: `u = dot(d, f)`(0 이상), 안쪽 `u < Length - t && |v| < HalfWidth - t`를 비운다 → 뒤 변이 없는 ㄷ자.
- 산탄의 부채꼴 폭발(`AShotgunBlast`)을 차징에서 뺐다(`ChargedBlastClass` 삭제). 판정 모양과 다른 피자 조각 모양이 보여서 범위를 헷갈리게 했다.

### 차징 루프음
- `SW_ChargeHum`: 55/110/82.5Hz 웅웅음 3개가 엇갈려 부풀었다 줄어드는 2초 루프. 세 주파수 모두 2초에 정수 주기라 이음매가 없다(그래서 잔향도 넣지 않았다). `bLooping` 켬.
- `APlayerCharacter::UpdateChargeHum`(Tick): `IsChargingMelee()`가 참이 되면 `SpawnSoundAttached` + 0.15초 페이드 인, 끝나면 0.12초 페이드 아웃. 재생 중에는 음높이를 차징 비율에 따라 0.85 → 1.15로 올린다(`ChargeLoopPitchStart/Full`) — 소리만으로도 "모이고 있다"가 들리게.

### 휘청과 피격 이펙트 (`UHitReactionComponent`)
- 휘청: 맞으면 `BodyMesh`(이름은 `LeanComponentName`)를 발(캡슐 바닥)을 축으로 맞은 방향으로 기울인다. 축 = Up x 맞은 방향이고, 이 축으로 돌리면 윗몸이 맞은 방향(뒤)으로 넘어간다. 각도 곡선 `GetLeanAngleAt`: 0.06초 만에 `HitLeanAngle`(16도, 엘리트 BP는 8도)까지 → 코사인으로 살짝 앞으로 되튕기며 0.42초에 0. 매 틱 원래 자세(시작 때 저장한 상대 트랜스폼)에서 다시 계산하므로 오차가 쌓이지 않고, 끝나면 원래 자세로 되돌린다.
  - 스켈레탈 애니메이션이 없는 기본 도형 몸이라 절차적 회전으로 만들었다. 판정·이동과는 무관하고 메시만 기울인다.
  - 플레이어(조종 중인 폰)는 하지 않는다(요청: "맞은 적"). 플레이어 몸은 `VisualPivot` 포즈가 따로 있어 겹치지 않게 하려는 이유도 있다.
- 피격 이펙트: `HitEffectClass`(`BP_HitSpark`)를 몸 표면의 맞은 쪽(중심 - 맞은 방향 x 반지름 x 0.9, 가슴 높이)에서 때린 쪽으로 터뜨린다. 연출 묶음(0.05초) 기준이라 산탄 여러 발은 이펙트 하나다. 적 5종과 플레이어에 지정했다.

### 메시 파티클 `AMeshBurst` (Niagara 대신)
- 요청은 "나이아가라든 뭐든"이었다. Niagara 대신 InstancedStaticMesh 큐브 파티클로 만들었다. 이유: (1) 이 프로젝트의 다른 이펙트(산탄 폭발, 차징 알갱이)와 같은 방식이고 복셀 아트와 결이 맞는다. (2) 모양이 전부 프로퍼티(개수, 속도, 원뿔, 중력, 감속, 크기, 늘이기, 섬광)라 MCP로 만들고 조정하기 쉽다. Niagara는 MCP로 모듈 그래프를 짜야 해서 다루기 어렵다. (3) 플러그인·모듈 추가가 없다.
- 위치는 시간 적분(감속 `exp(-Drag·dt)`, 중력). 크기는 시작 → 끝으로 줄며 사라진다. `bAlignToVelocity`면 진행 방향으로 `Stretch`배 늘인다(줄기). 섬광 구는 `FlashTime` 동안 사인 반 주기로 커졌다 작아진다.
- BP 3개: `BP_HitSpark`(노란 발광 파편 9개 + 섬광), `BP_DashDust`(흙먼지 14개, 수평 원뿔로 뒤로), `BP_DashTrail`(하늘색 가는 줄기 3개, 대시 방향으로 길게). 색 MI: `MI_HitSpark`, `MI_Dust`, `MI_DashStreak`(M_Character 자식).

### 대시 이펙트
- `Dash()`에서 발밑에 `DashDustClass`를 뒤로, 대시하는 동안 `UpdateDashTrail`(Tick)이 `DashTrailInterval`(0.03초)마다 몸 위치에 `DashTrailClass`를 뒤로 뿌린다.

### 에셋과 용량 (이 라운드)
- BP 3개 + MI 3개 + 루프음 1개(약 86KB WAV). 합계 수백 KB 미만으로 한도 영향 없음.

## 플레이 피드백: 불타는 탄약, 피격 이펙트 강화, 사망 팝

### 불타는 탄약
- 드롭: `ATopDownGameMode`가 탄약 드롭(15%)이 나왔을 때 그중 `BurningAmmoChance`(5%)로 `BurningAmmoPickupClass`를 대신 떨어뜨린다. 요청대로 따로 굴리는 확률이 아니라 탄약 드롭 안에서 나뉜다(전체 약 0.7%).
- 아이템: 새 클래스 없이 `AAmmoPickup::BurningDuration`(> 0이면 불타는 탄약). 줍기 규칙·자석·외곽선이 같고 효과만 다르기 때문이다. 불타는 탄약은 탄창이 가득해도 먹는다.
  `BP_BurningAmmoPickup`(BP_AmmoPickup 복제): 5초, 탄 메시를 발광 주황(`MI_ShellBurning`, `MI_Ember`)으로, 획득음 `SW_BurningAmmoPickup`, 0.1초마다 불씨(`BP_Embers`: 위로 떠오르는 작은 발광 큐브).
  불씨는 `APickupBase`에 넣은 범용 `AmbientEffectClass`/`AmbientEffectInterval`로 낸다(다른 아이템에도 쓸 수 있게).
- 효과: `APlayerCharacter::StartShotgunBurning(Duration)` — 끝 시각을 기록하고 탄창을 채운다(재장전 중이면 즉시 끝). `FireShotgun`은 불타는 동안 탄을 줄이지 않는다. 연사 간격(0.4초)은 그대로라 무한 난사가 아니라 "재장전 없이 계속"이다. 다시 먹으면 남은 시간이 처음부터.
- 소리: `SW_ShotgunBurnLoop`(4초 루프: 낮게 거른 화염 노이즈 + 쉬익 + 불규칙한 틱틱 46개 + 가끔 장작 튐), 차징 루프음과 같은 방식(`UpdateShotgunBurnSound`, 페이드 인 0.2초/아웃 0.4초).
- UI(`UShotgunAmmoWidget`): 불타는 동안 탄 뒤에 `FlameImage`(BindWidgetOptional)를 보이고, 링을 재장전 대신 남은 시간 비율 + 노란색(`RingBurningColor`)으로 쓴다. 불꽃은 `M_UIFlame`(UI 도메인, 반투명): UV를 12칸으로 끊은 픽셀 불꽃, 두 사인파로 높이가 일렁이고 아래 노랑 → 위 주황. 위젯 순서 Ring → Flame → Shells라 불꽃이 탄 뒤에 보인다.

### 피격 이펙트 강화
- "거의 안 보임"의 원인: 파편이 작고(7cm, 9개) 몸 표면 안쪽·가슴 높이에서 터져서 몸 메시와 위에서 내려다보는 카메라 각도에 가려졌다.
- 수정: 위치를 몸 표면 바로 바깥(반지름 x 1.15), 높이 캡슐 반높이 x 0.4로 올렸다. `BP_HitSpark`: 파편 18개, 12cm, 속도 450~1100, 수명 0.4초, 늘이기 2.6, 섬광 130cm/0.12초. `MI_HitSpark`: 흰노랑 + Glow 12.

### 사망 팝 (한 곳에서 관리)
- `ATopDownGameMode::HandleEnemyDeath`가 모든 적의 죽음에 `SpawnDeathPop`을 부른다(누가 죽였든). 몸을 숨기고(`SetActorHiddenInGame`) 그 자리에서 `BP_DeathPop`을 터뜨린다. 사망 연출이 GameMode 한 곳에만 있어서 적 종류가 늘어도 이곳과 데이터만 보면 된다.
- 미리 정한 값: 색은 `UEnemyData::DeathColor`(각 적 몸 MI의 Color를 그대로 옮김), 크기·퍼짐은 `DeathPopScale`(근거리 1, 원거리 0.9, 러너 0.65, 엘리트 1.7, 포격형 1.4). 조각 크기 분포는 `BP_DeathPop`의 `PresetSizes`(16개: 1.8 ~ 0.3)로 고정해 두고, 죽을 때는 방향·위치 난수만 뽑는다.
- `AMeshBurst` 확장: `SpawnBurst(..., SizeMultiplier, Color)`. 크기와 속도(√배율)를 함께 키우고, 색은 파티클 컴포넌트에 다이내믹 머티리얼 하나를 만들어 `Color`만 바꾼다(조각 수와 상관없이 머티리얼 1개). 조각들은 InstancedStaticMesh 하나라 드로우콜도 1개다.
- 더 무거운 방법(적 메시를 실제로 쪼개기, 물리 시뮬레이션 조각)보다 이 방식이 싸고 복셀 아트에 맞는다. 조각 생성은 적 하나에 액터 1개 + 인스턴스 16개다.

### 에셋과 용량 (이 라운드)
- 머티리얼 1(`M_UIFlame`), MI 3, BP 3(`BP_BurningAmmoPickup`, `BP_Embers`, `BP_DeathPop`), 사운드 2(약 200KB WAV). 한도 영향 없음.

## 플레이 피드백: 검 궤적, 대검 소리, 달리기 자세와 검 끌기

- 불타는 탄약 확률 5% → 10% (`BurningAmmoChance`, C++ 기본값과 BP 둘 다).

### 검 궤적 (`APlayerCharacter::SwordTrail`)
- 플레이어의 InstancedStaticMesh 컴포넌트 하나(월드 좌표, `MI_SwordTrail` 푸른 발광)에 점을 모은다. 프레임마다 액터를 만드는 대신 점 배열을 다시 그려서, 궤적 점이 수백 개여도 드로우콜 1개다.
- 휘두르는 동안(콤보·회전: 휘두르기 구간, 차징: 내려찍는 0.08초) 매 Tick 지난 프레임 검 자세에서 지금 자세까지 5도 간격으로 보간하고, 칼날의 `SwordTrailInnerFraction`(0.35)~칼끝 구간에 점 6개씩 남긴다. 빠른 휘두르기도 끊기지 않는다.
- 점은 `SwordTrailLifetime`(0.2초) 동안 크기가 줄며 사라진다(칼끝 14cm, 손잡이 쪽 절반).
- 칼끝 거리 `SwordTipDistance`: 0이면 시작할 때 검 메시 바운드(+X 끝 x 스케일 + 상대 위치)로 계산한다. 검 모델을 바꿔도 따라간다.

### 대검 소리
- `SW_Melee`: 낮은 대역 바람이 부풀었다 빠지는 "후웅"(180→900Hz) + 가운데에만 얹힌 가르는 "쉭" + 70Hz 몸통. `SW_SpinSlash`: 같은 구성을 두 겹(한 바퀴).

### 달리기 자세와 검 끌기
- 기울기: `UpdateRunPose`가 속도(캐릭터 기준 방향, 최고 속도 대비 비율)로 목표를 정하고 `RunLeanInterpSpeed`로 따라간다. `ApplyVisualPose`에서 발을 축으로 `VisualPivot`을 이동 방향으로 기울인다(축 = Up x 방향, 쿼터니언). 기존 샷건 반동 기울기와 곱해서 둘이 같이 적용된다. 최대 `RunLeanAngle`(7도).
- 검 끌기: 무기가 쉬는 중(휘두르기·복귀·차징·내려찍기·샷건이 아님)이고 속도 비율 0.35 이상이면 `SwordDragAlpha`를 1로 올린다. 검 방향 = 이동 방향 + `SwordDragYawOffset`(150도, 뒤쪽 오른편), 검 각도 = 칼끝이 바닥에 닿는 각(asin(검 축 높이 / 칼끝 거리), 약 -16도). 공격을 시작하면(`StartWeaponSwing`) 즉시 0으로 돌려서, 휘두르는 궤적은 이전과 같이 판정 방향과 맞는다.
- 불똥: 끌고 있는 동안 `DragSparkInterval`(0.06초)마다 칼끝 바닥 지점에서 `BP_DragSpark`(피격 불꽃 `BP_HitSpark`를 복제해 작게: 5개, 5cm, 섬광 26cm)를 진행 반대쪽 위로 튀긴다.

### 에셋과 용량 (이 라운드)
- MI 1개, BP 1개, 사운드 2개 교체. 한도 영향 없음.

## 플레이 피드백: 칼끝 궤적, 두 색 불똥, 차징 앞쪽 1.5배

- 불타는 탄약 확률 10% → 20%.

### 칼끝 궤적 (그라데이션)
- 궤적 점을 칼끝 한 곳에만, 3도 간격으로 남긴다. 크기 = `SwordTrailSize`(30) x (1 - 수명비율)^`SwordTrailShrinkPower`(2), 수명 0.22초. 지금 칼이 있는 쪽 점은 막 태어나 크고, 휘두르기 시작한 쪽은 오래돼 작아서 궤적이 저절로 그라데이션이 된다.
- 한 프레임 사이에 채워 넣는 점들도 지나간 순서대로 태어난 시각을 나눠 주어(프레임 간격 x 위치 비율만큼 먼저), 프레임 경계에서 크기가 뚝 끊기지 않는다.
- 바닥의 판정 호(`SlashArc`)는 궤적과 겹쳐 가시성을 떨어뜨려서 `bShowSlashArc`(기본 false)로 끈다. 컴포넌트와 코드는 남겨 두어 다시 켤 수 있다(호의 방향 고정 동작은 그대로).
- 기존 `SwordTrailInnerFraction`(칼날 구간 샘플)은 없앴다.

### 두 색 불똥
- `AMeshBurst`에 `AltParticles`(두 번째 InstancedStaticMesh)를 넣었다. 메시가 지정되어 있으면 파티클을 번갈아 나눠 그린다. 인스턴스별 색(PerInstanceCustomData) 대신 컴포넌트를 하나 더 둔 이유: 공용 `M_Character`를 고치지 않고 MI 하나로 색을 정할 수 있다.
- `BP_HitSpark`, `BP_DragSpark`: 기본 파티클 `MI_HitSpark`(노랑 1, 0.82, 0.15) + 대체 파티클 `MI_HitSparkRed`(주홍 1, 0.2, 0.04), 둘 다 Glow 10.

### 차징 앞쪽 1.5배
- `ChargedForwardScale`(1.5): 첫 타 길이(`GetChargedFirstLength` = 600 x 0.75 x 1.5 = 675)와 파도의 앞쪽 증가폭(170 x 1.5 = 255)에 곱한다. 좌우(반폭 117, 증가폭 170)는 그대로. 파도 1 = 앞 930 x ±287, 파도 2 = 앞 1185 x ±457.
- 앞 띠가 옆 띠보다 두꺼워져서 `ShowRectBand`에 `FrontThickness`를 더했다. 머티리얼 파라미터를 늘리지 않으려고 `Dir`의 z 칸(방향은 xy만 씀)에 앞 띠 두께를 넣고, `M_AreaIndicator` Shape 2에서 `frontT = Dir.z`로 읽는다.

## 플레이 피드백: 이동 방향 회전, 대시 관통·5틱, 필살기

- 검 궤적 큐브 첫 크기 = 칼날 길이(`SwordTipDistance`) x `SwordTrailSizeRatio`(0.4). 큐브는 칼끝에서 손잡이 쪽으로 자기 크기만큼 걸쳐 놓아 칼날 바깥 40%를 덮는 띠가 된다("칼날의 0.4배"를 칼날 길이 기준으로 해석).
- 불타는 탄약 지속 5 → 8초(`BP_BurningAmmoPickup.BurningDuration`).

### 캐릭터 방향 = 이동 방향
- `bOrientRotationToMovement = true`, `RotationRate` Yaw 1440. 컨트롤러는 커서를 캐릭터 회전에 쓰지 않고 `SetCursorTarget`으로 지점만 넘긴다. `AimAt`은 테스트·내부용으로 남겼다.
- 수정(플레이 피드백: 마지막 이동 방향으로 공격하면 조작이 안 됨): 공격·스킬은 커서 방향. `FaceCursorForAttack()`이 콤보·차징 공격·샷건 시작 때 커서 쪽으로 즉시 돌리고 `AttackFacingHoldTime`(0.35초) 동안 이동 방향 회전을 끈다(휘두르는 검·판정 방향이 공격 중에 틀어지지 않게). `UpdateFacingMode()`(Tick)는 차징 중에는 커서를 계속 바라보게 하고, 유지 시간이 지나면 이동 방향 회전을 다시 켠다. 필살기는 원래 커서 방향. 대시·대시 베기는 이동 방향(경로) 그대로.

### 대시: 관통, 1.25배 범위, 5틱
- 관통: 대시 시작 때 캡슐의 Pawn 채널 반응을 Ignore로, 대시가 끝나면(Tick) Block으로 되돌린다. 두 물체가 서로 Block일 때만 막히므로 플레이어 쪽만 바꾸면 된다. 벽은 WorldStatic이라 그대로 막힌다. 죽을 때도 되돌린다.
- 범위: `DashSlashRangeScale`(1.25)을 길이(600 → 750)와 폭(156 → 195)에 곱한다. `DashSlashHalfWidth` 자체는 그대로 둔다 — 차징 첫 타 크기가 이 값을 기준으로 하기 때문이다.
- 5틱: 베는 순간 범위 안의 대상을 정해 두고(`DashSlashTargets`), `UpdateDashSlashTicks`가 0.1초 간격으로 `DashSlashDamage / 5`씩 5번 넣는다(첫 틱은 즉시). 틱마다 `SW_DashSlashTick`("딕")이 나서 "티디디딕"이 되고, 맞은 적의 피격 연출(번쩍·휘청·불똥)도 틱마다 나온다. 넉백이 5번 쌓이지 않게 약한 `DT_DashSlashTick`(넉백 60, 경직 0.12)을 쓴다.
- 비주얼: 바닥 직사각형 대신 `BP_DashSlashLines`(`AMeshBurst`, 새 `SpawnAlongLength`/`SpawnHalfWidth`로 경로 700 x ±180 안에 흩뿌린 가늘고 긴 줄기 9개, 진행 방향으로 늘임 45배).

### 필살기 (`UUltimateComponent`, Character/)
- 캐릭터에 붙는 컴포넌트. 캐릭터 상속을 늘리지 않고 기능을 조합한다. 캐릭터는 `OverridesWeaponPose()`일 때 검 Yaw/Pitch와 검 축 오프셋을 이 컴포넌트에서 받고, `LocksActions()` 동안 `CanAct()`가 false다.
- 게이지: `GameMode::HandleEnemyDeath`가 플레이어 처치 때 `UEnemyData::UltimateCharge`(일반 1, 러너 0.5, 엘리트 5)를 더한다. `ChargeRequired`(25)이면 준비, 준비되는 순간 `SW_UltReady`.
- 진행(시각의 함수, `Update`): 기 모으기 `ChargeTime`(1초) → 찌르기 → `WindDelay`(0.5초) 뒤 풍압 → `RecoverTime`(0.45초) 뒤 대기. 시작할 때 커서 방향으로 몸을 돌리고 이동을 멈추며, 전체 시간만큼 무적(`UHealthComponent::GrantInvincibility` 추가).
- 옥스 자세: 검 축을 캐릭터 기준 (-20, 32, 55)로 올리고(머리 오른쪽 옆) 칼끝을 조준 방향, Pitch -10도. 찌르는 순간 0.06초 만에 (95, 0, 20)으로 내지르고 0.3초 유지 뒤 돌아온다.
- 카메라: 스프링 암 `TargetOffset`(월드 좌표)을 조준 방향 x `CameraShift`(650)로 보간 이동. 팔 길이 1400·화각 90에서 화면 반폭이 약 1400cm라 캐릭터는 조준 반대편 화면 안에 남는다. 풍압 직후 돌아온다.
- 화면 포커스 `M_PP_UltFocus`(포스트 프로세스, 톤매핑 뒤): 카메라 `PostProcessSettings`에 블렌더블로 걸어 두고 가중치(`FocusWeight`)로 켜고 끈다. 매 Tick 캐릭터와 조준 방향을 화면 좌표로 투영해 `PlayerUV`, `AimDirUV`, `Aspect`로 넘긴다. 셰이더: 캐릭터를 지나 조준 방향으로 뻗은 선까지의 화면 거리로 띠(`BandWidth`)를 만들고, 캐릭터 뒤쪽은 띠도 어둡게(앞쪽 강조). 띠 밖은 90% 무채색 + 밝기 13%(가장자리는 더 어둡게, 방사형 비네트). 띠 안은 원래 색을 조금 빼서 무채색 톤에 맞춘다. 요청의 Horizontal Vignette / Gradient Mask / Horizontal Spotlight / Screen Space Gradient를 셰이더 하나로 합쳤다.
- 별빛: 컴포넌트가 만드는 InstancedStaticMesh(`UltimateMotes`, 72개, `MI_UltMote` 흰 발광). 나선 팔 3개를 따라 바깥(300cm)에서 칼날의 35~100% 지점으로 `MoteCycle`(0.5초)마다 소용돌이치며 빨려 든다.
- 찌르기: `ThrustLength`(4500) x 폭 ±`ThrustHalfWidth`(90) 직선 안의 적에게 150(`DT_UltThrust`: 넉백 500, 경직 0.8). `BP_UltThrust`(`AUltimateThrust`): 실린더 광선 두 겹(회색 바깥 + 흰 심지)이 0.07초에 뻗고 가늘어지며 사라짐 + 광선 축을 둘러싼 큐브 고리 9개가 시작점에서 멀수록 늦게·크게 퍼짐(소닉붐·마하 콘). 카메라 흔들림 2.6.
- 풍압: 2600 x ±280 안의 적에게 80(`DT_UltWind`: 넉백 1600). `BP_UltWindBlast`(같은 클래스, 광선 없이 굵은 고리 7개) + `BP_UltWindLines`(경로 2400 x ±280에 바람 선 24개). 흔들림 1.8.
- 무채색: 필살기 MI는 `MI_UltWhite`, `MI_UltGray`, `MI_UltMote`(M_Character 자식, 흰·회색 발광).
- 사운드 4개: 준비(심장 박동 두-근 + 반짝임), 기 모으기(낮게 차오르는 웅웅 + 빨아들이는 바람 + 올라가는 별빛 + 팽팽한 고음), 찌르기(크랙 + 슈왁 + 소닉붐 + 고리 압력파 6번 + 울림), 풍압(거대한 바람 + 낮은 울림 + 흙먼지).
- 입력: `IA_Ultimate`, IMC에 R, `ATopDownPlayerController::UltimateAction` → `APlayerCharacter::UseUltimate`.
- HUD: `UHUDViewModel`에 `UltimateRatio`, `bUltimateReady`. `WBP_HUD` SkillPanel에 `UltimateSlot`(대시 오른쪽): `UltimateGalaxy`(M_UIGalaxy: 40칸으로 끊은 픽셀 은하, 나선 팔 3개가 회전하며 중심으로 흐름), `UltimateIcon`(`MI_SkillUltimate`, 게이지만큼 원형 채움), `UltimatePulse`(흰 원 테두리), "R · 필살기". 준비되면 위젯 Tick이 심장 박동 곡선(`HeartbeatAt`: 큰 박동 + 0.22초 뒤 작은 박동, 0.9초 주기)으로 아이콘을 키웠다 줄이고, 고리를 박동마다 1 → 1.7배로 퍼뜨리며 흐리게 한다. 박동은 화면 연출이라 위젯에 둔다(로직은 ViewModel).

### 필살기 다듬기: 2초 기 모으기, 차오르는 어둠, 진공 사운드, 파칭
- `ChargeTime` 1 → 2초. 옥스 자세·찌르기·풍압 시점은 모두 `ChargeTime` 기준이라 같이 밀린다.
- 차오르는 어둠: 포커스 셰이더의 밝은 띠 폭을 기 모으는 동안 `FocusBandStart`(1.4, 사실상 화면 전체)에서 `FocusBandWidth`(0.09)까지 SmoothStep으로 좁힌다(`CurrentBandWidth`). 띠 밖이 어두워지므로 화면 외곽부터 칼날 방향의 띠 쪽으로 어둠이 2초에 걸쳐 차오른다.
- 가장 어두운 정도 절반: 띠 밖 밝기 13% → 56.5%(어두워지는 양 87% → 43.5%), 가장자리 추가 어둠도 절반(x0.5 → x0.75).
- 진공(소리 줄이기): 런타임 `USoundMix` 하나를 `PushSoundMixModifier`로 걸고, 매 Tick `SetSoundMixClassOverride`로 기본 SoundClass(Master, `UAudioSettings::DefaultSoundClassName`)의 볼륨을 덮어쓴다. 기 모으기 동안 1 → 0(찌르기 `DuckSilentLead` 0.3초 전 무음), 찌르기부터 `DuckRestoreTime`(0.8초)에 0 → 1, 끝나면 덮어쓰기를 지우고 믹스를 뺀다(EndPlay에서도). BGM과 모든 효과음이 같이 줄어든다.
- 필살기 자신의 소리(피칭·파열음·콰과광)는 `SC_Ultimate`(엔진 Master를 복제한, 부모·자식 없는 독립 SoundClass)에 두어 진공 중에도 줄지 않는다. MCP DataAsset 생성으로는 SoundClass를 만들 수 없어 복제로 만들었다.
- 파칭: 찌르기 `GlintLead`(0.12초) 전에 칼끝에서 `BP_UltGlint`(흰 섬광 95cm + 사방으로 짧게 튀는 가는 빛줄기 8개)와 `SW_UltPing`("피칭": 짧은 때림 + 3.5kHz·5.3kHz 맑은 종소리 + 금속 울림).
- 사운드 교체: `SW_UltCharge`(2초 "슈우웅": 낮은 바람이 천천히 부풀었다 빠짐 + 아주 낮은 웅), `SW_UltThrust`("파열음": 찢어지는 크랙 + 넓은 대역 파열 + 깊은 쾅), `SW_UltWind`("콰과광": 무거운 폭발 세 번이 굴러가듯 이어짐 + 휩쓸리는 바람 + 길게 울리는 땅 + 파편).

### 필살기 다듬기 2: 회색 띠, 태풍의 눈, 블랙홀, 들리는 충격파
- 회색 띠: 찌른 뒤 화면 연출이 풍압 때까지 천천히(보간 7) 빠지면서, 무채색으로 바꾼 띠가 카메라 복귀와 함께 움직이며 회색 줄처럼 남았다. 연출은 기 모으는 동안에만 켜고, 찌르는 순간 `FocusFadeOutSpeed`(22)로 빠르게 걷는다. 테스트에 "풍압 시점에 가중치 < 0.05" 추가.
- 가장 어두운 정도 x1.75: 어두워지는 양 43.5% → 76%(띠 밖 밝기 0.565 → 0.239).
- 태풍의 눈: 게임 소리 줄이기를 두 단계로. 기 모으는 동안 `DuckEyeLevel`(0.45)까지 천천히 줄다가 눈(찌르기 0.3초 전)에서 `DuckEyeDropTime`(0.12초)에 무음. `SW_UltCharge`도 같은 흐름: 낮은 슈우웅 + 바람 알갱이의 밝기가 회전하듯 오르내리고 회전이 2 → 10Hz로 빨라지며 커지다가 1.7초에 뚝 끊기고 아주 작은 웅웅만 남는다. 이 소리는 `SC_Ultimate`로 옮겨 게임 소리 줄이기와 따로 움직인다.
- 피칭: 순수한 종소리에서 칼 번뜩임으로 — 빠르게 치켜 오르는 "피"(1.8 → 5.2kHz) 바로 뒤 밝은 금속 쓸림 노이즈 + 살짝 어긋난 두 금속 울림(1480/1517Hz)의 "칭".
- 콰과광이 안 들린 원인: 이전 소리는 대부분 25~85Hz 저음이라 일반 스피커·이어폰에서 거의 재생되지 않았다. 폭발 세 번마다 고역 크랙 + 1~4kHz에서 시작해 어두워지는 몸통 + 150Hz 쾅과 300Hz 배음을 넣고, 압력파 고리 6번(중역), 800~4kHz 거센 바람, 돌 깨짐·흙 파편, 땅울림을 더했다(2.6초).
- 다시 가져온 사운드는 SoundClass 지정이 초기화되므로(BGM 루프 설정과 같은 현상) 다시 `SC_Ultimate`로 지정했다.
- 블랙홀 유입(`InfallMotes`, 56개, `MI_UltGray`): 사방에서 칼날의 한 점(칼날 50~100%)으로 거리 ∝ (1-p)^2로 가속하며 빨려 들고, 끝에서 70도 휘감기며, 빠를수록 진행 방향으로 최대 9배 늘어난다. 보이는 수 = 전체 x (0.25 + 0.75 x 진행도). 은하수 별빛(`Motes`)과 같은 생성 함수(`CreateMoteLayer`)를 쓴다.

### 필살기 다듬기 3: 회색 톤·세로 줄 제거, 여파(진심 펀치 뒤 바람), 파인 바닥, 파편
- 회색 톤과 세로 줄의 진짜 원인(셰이더): (1) 화면 전체를 90% 무채색으로 바꾸고 띠 안도 65% 무채색이라 맵이 회색 톤이 됐다. (2) "앞쪽 강조"로 캐릭터 뒤쪽 띠를 따로 어둡게 해서, 캐릭터를 지나 조준 방향에 수직인 경계선이 생겼다(좌우로 조준하면 세로 줄). (3) 앞쪽만 1.08배로 밝혀서 경계 양옆이 희고 검게 갈렸다. 셰이더를 비네트만 남기도록 다시 썼다: 띠까지 거리로 밝기만 곱한다(`c * lerp(0.239 x 가장자리, 1, band)`). 색은 바꾸지 않는다.
- 여파(`PerformAftermath`, 후속타 `AftermathDelay` 0.35초 뒤): `AftermathLength` 3600 x ±650 안에 40(`DT_UltWind`, 넉백 1600). 효과: `BP_UltAftermath`(광선 없는 `AUltimateThrust`, 큐브 48개짜리 고리 5개가 150 → 1300cm로 1초에 퍼짐), `BP_UltStormLines`(경로 3000 x ±900에 회색·흰 줄기 70개, 1800~3000cm/s, 70배 늘임), `BP_UltDebris` x 4곳(돌 `MI_DebrisRock` + 흙 `MI_DebrisSoil`을 `AltParticles`로 반반, `PresetSizes` 26개로 큰 덩이~작은 조각, 위로 튀며 중력으로 떨어짐), 진동 4.5. 복귀 시간 0.45 → 0.6초, 카메라는 여파까지 조준 쪽에 머문다.
- 파인 바닥 `AGroundScar`(Combat/) + `M_GroundScar`: 바닥 위 평면 하나에 월드 좌표를 12cm 칸으로 끊어 고랑을 그린다. 시작은 좁고 앞으로 넓어지며 끝에서 가늘어짐, 칸·48cm 덩어리 난수로 들쭉날쭉한 가장자리, 깊은 안쪽(어두운 흙) + 테두리 둔덕(밝은 흙) + 바깥 금(드문드문). 0.08초에 나타나 4초 중 마지막 1.2초 동안 흐려진다. 메시는 바꾸지 않는다(착시).
- 사운드: `SW_UltAftermath`(3.8초, `SC_Ultimate`, 볼륨 1.6): 파열(14kHz 크랙 + 터지는 몸통) + 쿵(70Hz와 160Hz 배음) + 진동(낮은 알갱이 60개가 덜덜) + 묵직한 낮은 바람 충격파(80~250Hz 몸통 + 200~700Hz 포효가 일렁이며 길게) + 고역 바람 + 돌·흙. `SW_UltWind` 볼륨 1.4.

### 필살기 와이드 카메라, 조준 조정, 대시 틱 소리 버그
- 와이드: `UUltimateComponent::ArmLengthScale`을 필살기 동안 `WideArmScale`(1.45)까지 올리고(`WideInterpSpeed` 3), 캐릭터가 팔 길이를 정하는 한 곳(`UpdateChargeVisuals`: 차징 줌과 곱함)에서 곱한다. 팔 길이를 두 군데서 쓰면 서로 덮어쓰기 때문이다. 카메라 이동·와이드는 여파 + `CameraHoldAfterAftermath`(0.4초)까지 유지하고, 그 뒤 `CameraReturnSpeed`(1.6)로 천천히 돌아온다(대기 상태가 된 뒤에도 Update가 계속 보간한다).
- 조준 조정: 기 모으기 `AimAdjustTime`(1초) 동안은 매 Update에서 캐릭터의 커서 지점(`GetCursorTarget`)으로 조준 방향과 몸을 다시 맞춘다. 그 뒤에는 고정.
- 대시 틱 소리 버그: 틱마다 벤 적이 없어도 `SW_DashSlashTick`을 냈다. 그 틱에 실제로 데미지를 넣은 대상이 있을 때만 내도록 고쳤다(`GetDashSlashTicksWithHit`로 테스트).

### 샷건 연출: 큰 탄환, 총구 연기, 탄피 (`AShellCasing`)
- 탄환: `BP_ShotgunPellet`의 보이는 메시만 2배(0.1/0.1/0.26 → 0.2/0.2/0.52). 충돌 구(반지름 10)는 그대로 둬서 판정·밸런스는 바뀌지 않는다.
- 총구 연기 `BP_MuzzleSmoke`(MeshBurst, `MI_Smoke` 회색 큐브 12개, 위로 뜨는 중력 +140, 0.9초 동안 작아짐). 위치는 `GetShotgunMuzzleLocation()` = 샷건 메시 로컬 바운드의 +X 끝을 월드로 변환(소켓 없이도 총이 바뀌면 따라간다). 반동 자세(`ApplyVisualPose`)를 적용한 뒤에 잡는다.
- 탄피 `AShellCasing`(Combat/): 물리 엔진 대신 직접 움직인다(중력 -2200, 바닥 높이에서 수직 0.38·수평 0.55배로 튕김, 수직 속도 90 미만이면 눕는다). 평평한 아레나라 충분하고, 연사로 탄피가 쌓여도 물리 바디 비용이 없으며 캐릭터·적을 막지 않는다. 총 가운데(약실)에서 오른쪽 위·살짝 뒤로(`ShellEjectVelocity` (-120, 260, 420), 발마다 흩음) 튀어나와 1080도/초로 뒹군다. 처음 0.6초 동안 0.035초마다 `BP_ShellSmoke`(작은 연기 2개)를 남긴다. 누운 뒤 4초 → 0.5초 동안 작아지며 사라진다. 생김새: 큐브 몸통(`MI_ShellRed`) + 황동 머리(`MI_WeaponBrass`), 탑다운에서 보이게 실제보다 크게(길이 약 12cm).
- 소리 `SW_ShellDrop`(0.2초): 닿는 순간 마찰 + 속 빈 플라스틱 "톡" + 몸통 + 황동 테 "팅". 튈 때마다 볼륨 1/n, 피치 +8%씩 올려 "탁, 타닥". 용량: 사운드 약 10KB, BP·MI 합쳐 약 0.1MB.

### 콤보 3타 칼날 용오름 (`ABladeTornado`)
- 이유: 3타가 1·2타보다 약간 센 원형 베기일 뿐이라 쓸 이유가 없었다. 회전 베기 뒤 더 넓은 원에 지속 판정을 더해 마무리 타의 보상을 만든다.
- 구조: 판정과 연출을 한 액터(`Combat/BladeTornado`)가 맡는다. 플레이어는 3타 때 생성하고 `Init(원인, 컨트롤러, 위치, 바닥Z, SpinRadius x TornadoRadiusScale(1.5), 회전 베기 데미지 x TornadoDamageScale(1))`만 부른다. 위치는 생성 때 고정해서 플레이어가 움직여도 용오름은 그 자리에 남는다. 플레이어 클래스에 틱 상태를 더 늘리지 않기 위해 대시 베기 틱과 달리 별도 액터로 뺐다.
- 판정: `StartDelay`(0.15초, 회전 베기 0.18초가 다 돈 뒤) 뒤 `Duration`(0.5초)에 `TickCount`(5)틱을 0.1초 간격으로. 틱마다 원 안의 살아 있는 대상에 전체/5를 `ApplyPointDamage`(`DT_DashSlashTick`). 방향은 가운데 쪽이라 넉백이 끌어당김이 된다(밖으로 밀면 5틱 동안 원 밖으로 튕겨 나가 틱을 다 못 맞는다).
- 연출(ISM 4개 + 평면 1개, Niagara 없음): 칼날 42개(`MI_UltWhite`, 큐브 130x16x4)가 나선으로 돌며 0.45초마다 바닥→꼭대기(900cm), 깔때기 반지름 0.3R→1.05R, 위로 갈수록 느리게 돈다. 바람 줄기 90개(`MI_UltGray`)는 안쪽에서 1.4배 빠르게. 잔해 돌·흙 22개씩(`MI_DebrisRock`/`MI_DebrisSoil`)이 원 안 여기저기서 굴러 돌며 가운데로 빨려 올라간다. 인덱스별 고정 난수(Hash01)로 매 프레임 같은 궤적을 만든다. 0.12초에 솟구쳐 커지고, 판정이 끝나면 0.35초 동안 흩어진다.
- 바닥 자국 `M_BladeSwirl`(`M_GroundScar`를 복제해 코드만 바꿈, 파라미터 Center/Radius/Opacity): 12cm 칸으로 5갈래 나선 칼자국(깊은 안쪽 + 한쪽 흙 둔덕) + 사이사이 가는 금 + 가운데 짓눌린 흙. 0.1초에 패이고 3초 중 마지막 1초 동안 흐려진다.
- 사운드 `SW_BladeTornado`(1.4초): 첫 판(높은 2.4kHz 짧은 쇳소리 10번)이 "동전 떨어지는 소리" 같다는 피드백으로 전면 교체. "쿠와왕"(95→38Hz 쿵 + 190Hz 배음 + 터지는 몸통 + 출렁이는 낮은 포효 14알갱이) + 솟구치는 바람(차단 주파수 350→4200Hz로 쓸려 올라감 + 높은 바람결 + 초당 6바퀴로 일렁이는 중역 회오리) + 칼날끼리 부딪힘 5번(0.1초 간격, 틱 리듬: 맞닿는 순간 + 980~1300Hz 무거운 "깡"을 길게 + 맞은편 1.5kHz + 긁히는 마찰 + 몸통) + 돌·흙. 금속음을 낮추고 길게 울리게 한 것이 "동전" 느낌을 없애는 핵심이다. 벤 적이 있는 틱마다 `SW_DashSlashTick`. 용량: 약 0.1MB.
- 테스트 월드에서는 새로 생긴 액터가 Tick하지 않아 테스트가 `Advance`를 직접 부른다(`AGroundScar`와 같음).

### BGM 교체: 현악 (참고: 'Lumière')
- 참고곡: 클레르 옵스퀴르: 33 원정대의 'Lumière'(작곡 로리앙 테스타르). 리뷰에서 신낭만주의·프랑스풍으로 평가되는 현악 중심 사운드트랙. 멜로디와 화성 진행은 옮기지 않고 분위기만 따른 새 곡을 합성했다(토이 프로젝트여도 원곡 선율 복제는 하지 않는다).
- 합성기에 활 현 목소리 `Bowed`를 추가했다: 톱니파에 가까운 배음 10개(1/k x bright^k) + 늦게 걸리는 5.3Hz 비브라토 + 아주 약한 활 마찰 노이즈 + 사인 곡선 어택(부드럽게 켜기). bright로 첼로(0.72, 따뜻)·바이올린(0.82, 밝음)·비올라 패드(0.6)·콘트라베이스(0.55)를 나눈다.
- 구성: D단조 72BPM 4/4, 16마디(53.3초). A(첼로 선율 + 바이올린 긴 음) / B(바이올린 선율 + 첼로 대선율). 비올라 화음 패드(어택 0.9초로 부풀었다 가라앉음), 콘트라베이스 근음, 하프풍 8분음 아르페지오. 잔향 0.38/0.75(연주회장, 효과음의 야외 잔향과 따로).
- 통기타(`Pluck`): 하프풍 아르페지오를 핑거피킹으로 바꿨다(1·3박 엄지 근음 + 나머지 8분음 화음). 통기타 선율은 첼로·바이올린이 긴 음을 끄는 4·8·12·14·16마디에만 짧게 넣어, 두 선율이 동시에 움직이지 않게 했다(겹치면 탁해진다).
- 다시 가져오면 `bLooping`이 꺼지므로 다시 켰다. 용량: uasset 약 1.4MB(이전 0.56MB). 한도 영향 없음.
- 필살기 직후 비네트가 잠깐 보이던 버그: 포스트 프로세스 블렌더블 가중치가 0~1 사이면 엔진이 머티리얼 파라미터를 "머티리얼 기본값 ↔ 넣은 값"으로 섞는다. 페이드 인 동안 기본값(좁은 띠 0.09, 화면 가운데, 가로 방향)이 섞여 좁은 비네트가 잠깐 그려졌다. 가중치는 켜짐 1 / 꺼짐 0만 쓰고 세기는 `Strength` 파라미터로만 조절하도록 고쳤다. 화면 위치를 못 구한 프레임에는 켜지 않는다.

### 빌드: Unity 끔
- 바뀐 파일이 많아지자 Unity 묶음 구성이 달라져, 파일마다 익명 네임스페이스에 둔 같은 이름의 상수(`ProgressParam`, `DirParam` 등)와 테스트 도우미가 한 묶음에서 충돌했다. `Build.cs`에 `bUseUnity = false`. 파일 하나씩 컴파일하므로 이런 충돌이 없고, 고친 파일만 다시 컴파일한다.

### 에셋과 용량 (이 라운드)
- 머티리얼 2(`M_PP_UltFocus`, `M_UIGalaxy`), MI 4, BP 4, DT 3, IA 1, 사운드 5개(약 250KB). 한도 영향 없음.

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
| `TopDown.Player.ShotgunSpread` | 200cm 거리에서 정확히 5발(30) 명중, 부채꼴 밖은 빗나감 (투사체 판정 폭 = 캡슐 + 탄 반지름) |
| `TopDown.Combat.HealthInvincibilityAndDeath` | 무적 0.5초, 회복 상한과 반환값, 무적 0이면 연속 피격, 사망 시 HP 0 고정·충돌 끔·회복 무시 |
| `TopDown.Player.Dash` | 루트 모션(+X, 0.25초, Override, 속도 곡선), 곡선을 따로 적분한 예상 거리 600±5cm, 곡선이 음수 아님, 출발 직후 빠르고 끝부분 느림, 대시 상태 해제, 쿨다운 |
| `TopDown.Game.KillCountAndGameOver` | 기본 GameMode/GameState 클래스, 플레이어 처치만 +1, 게임 오버 이후 처치 무시 |
| `TopDown.Input.DefaultMappingContext` | IMC의 런타임 매핑(`DefaultKeyMappings`) 7개와 키→액션 연결, IA_Move가 Axis2D, 컨트롤러 BP의 입력 에셋 참조 |
| `TopDown.Enemy.DataAndAutoPossess` | 두 적의 HP/속도가 데이터 값, AI 자동 빙의, 원거리는 탄 클래스 있음, DamageType 지정 |
| `TopDown.Enemy.MeleeChaseWindupAttack` | 추적 입력 방향, 사거리 안 정지, 준비 시간 동안 무피해 → 판정, 쿨다운, 준비 중 빠져나가면 빗나감 |
| `TopDown.Enemy.RangedProjectile` | 준비 후 탄 생성, 탄 방향·속도·데미지·Instigator, 쏜 적/다른 적은 통과, 플레이어만 맞고 탄 파괴 |
| `TopDown.Enemy.IdleWhenNoTargetOrGameOver` | 플레이어 없음/게임 오버면 대기, 사망 시 AI 해제와 수명 설정 |
| `TopDown.Game.EnemySpawning` | 바닥 없으면 거부, WorldDynamic 바닥 인식, 띠 안 스폰·바닥 위 높이, 최대 12, 사망 시 감소·처치 수, 게임 오버 시 중지 |

| `TopDown.Item.HealthPickup` | 회복량·수명, 가득 차면 안 먹음, 적은 못 주움, 다친 플레이어는 회복·아이템 파괴, 최대 HP 초과 없음, 사망 시 못 주움 |
| `TopDown.Game.PickupDropOnKill` | 확률 100%면 처치 자리에 드롭, 플레이어 처치가 아니면 없음, 확률 0%면 없음, 게임 오버 뒤 없음 |

| `TopDown.UI.DelayedHealthBar` | 피해 시 빨간 바 유지 → 0.4초 뒤 감소, 앞쪽 바 아래로 내려가지 않음, 회복은 즉시 |
| `TopDown.UI.DamageNumberPop` | 팝 크기 곡선(0.5 → 1.6 → 1), 최댓값, 불투명도 |
| `TopDown.UI.DamageNumberColorAndMerge` | 적 피격 노랑, 플레이어 피격 빨강, 같은 순간 두 발은 숫자 하나(합산), 시간이 지나면 새 숫자 |
| `TopDown.UI.HUDViewModel` | HP·비율 반영과 FieldNotify 알림, 중복 구독 없음, 처치 수, 대시·산탄 쿨타임 반영과 해제 |

| `TopDown.Feedback.HitReactionEnemy` | 플래시·경직·넉백(방향, DamageType 세기, XY만), 같은 순간 여러 발은 데미지는 발마다·연출은 1회, 경직 해제, 새 연출 |
| `TopDown.Feedback.StaggerCancelsEnemyAttack` | 공격 준비 중 경직 → 대기 상태, 공격 취소, 원래 판정 시각에도 피해 없음 |
| `TopDown.Feedback.PlayerHitNoStagger` | 플레이어는 플래시·넉백은 받지만 경직 없음, 바로 행동 가능 |
| `TopDown.Feedback.ShotgunPelletFlight` | 7발 투사체, 수명 = 사거리/속도, 진행 방향을 봄, 전체 40도, 사거리 절반만큼 날아감 |
| `TopDown.Feedback.ShotgunPelletBlast` | 부채꼴 판정(안·반각 밖·반지름 밖·뒤쪽·몸 걸침), 실제 발사: 앞 적은 탄만(94), 뒤 적은 폭발(96), 옆 적은 무사(100), 폭발 효과 1개와 파편 |
| `TopDown.Content.EliteCharge` | 멀면 돌진, 경로 예고(직사각형), 방향 고정·포커스 해제, 0.5초 뒤 달림, 슈퍼아머, 닿으면 1회만 데미지, 끝나면 돌진 쿨다운 |
| `TopDown.Content.EliteSlam` | 가까우면 내려찍기, 원형 예고, 다 차기 전엔 안 맞음, 원 안 데미지·밀어내기·충격 섬광, 원 밖으로 나가면 회피, 경직으로 취소 |
| `TopDown.Content.RunnerAndSpawnRules` | 러너가 근거리보다 빠르고 약하고 작음, 공격, 무리 3마리 스폰, 엘리트 첫 쿨다운·동시 1마리·사망 후 재스폰 |
| `TopDown.Content.MeleeCombo` | 1·2타 반타원(뒤 안 맞음), 3타 원형 2배(뒤도 맞음, 원 밖 안 맞음), 3타 뒤 긴 쿨타임, 3타 다음 1타, 쉬면 초기화, 3타 뒤 칼날 용오름(반지름 570, 0.15초 전엔 틱 없음, 5틱 모두 적중, 420·뒤쪽 +40, 700 무사, 칼날·잔해 보임, 바닥 자국) |
| `TopDown.Content.MeleeCharged` | 짧은 클릭 = 1타, 꾹 = 차징 진행도, 차징 중 카메라 줌·알갱이·검을 머리 위로, 첫 타 크기 = 대시 베기 x 0.75, 차징 중 루프음 켜짐·떼면 꺼짐, 첫 타 길이 675(앞쪽 1.5배)·반폭 117, 첫 타는 앞 직사각형만(옆·뒤·800 무사), 파도 1·2는 ㄷ자 띠만(안쪽 무사, 앞과 옆으로 퍼짐, 뒤는 무사, 가장 큰 사각형 밖 무사), 앞으로 밀린 적은 다음 파도에 다시 맞음, 테두리 표시 2개, 부채꼴 폭발 없음, 검이 바닥에 박힘, 방출, DT 넉백 3배·경직 2배와 실제 적용, 줌 복귀, 대시해도 차징 유지 |
| `TopDown.Content.AmmoPickupAndMagnet` | 탄 2발이면 못 먹음, 1발이면 1발만 채우고 사라짐, 재장전 중 먹으면 즉시 2발, 가득이면 자석 없음·제자리, 받을 수 있으면 끌려와서 먹힘, 회복약 메시·외곽선(같은 메시, 더 큼, M_Outline), HP 가득이면 회복약 못 먹음 |
| `TopDown.Content.EliteArtillery` | 멈추는 거리 900 이상, 곡사 포탄(포탄 수, 착탄 원 예고 수, 비행 중 무피해, 발밑 착탄 데미지), 스프링클러(여러 줄기, 계속 뿌림, 시간 뒤 끝), 레이저(방향 고정, 직사각형 예고, 선 위 데미지), 패턴 순환 순서 |
| `TopDown.Content.ShotgunMagazine` | 2발, 발마다 투사체 7개, 반동으로 뒤로 밀림, 연사 간격 안에는 불가, 다 쓰면 5초 재장전·그동안 불가, 재장전 뒤 2발 |
| `TopDown.Content.HitLeanAndEffects` | 근접에 맞으면 이펙트 1개(파편 있음, 적의 플레이어 쪽 면), 휘청 방향 = 맞은 방향, 곧바로 8도 이상·몸 윗쪽이 뒤로 기움, 중간에 되튕김, 끝나면 0도·원래 자세, 플레이어는 휘청 없음, 대시 시작에 흙먼지 + 바람 줄기, 대시 중 줄기 추가 |
| `TopDown.Content.BurningAmmoAndDeathPop` | GameMode 탄약 드롭의 일반/불타는 클래스, 가득이면 일반은 못 먹고 불타는 탄약은 먹음, 불타는 중·장작 소리, 5번 쏴도 탄 유지·재장전 없음, 남은 비율 감소, 5초 뒤 끝·소리 끝·다시 탄이 줌, 적 사망 시 그 색의 팝 1개(조각 8개 이상)와 몸 숨김 |
| `TopDown.Content.SwordTrailAndRunPose` | 처음엔 궤적 없음, 콤보 1타 휘두르는 동안 궤적 점, 끝나면 사라짐, 달리면 몸이 이동 방향으로 기울고 검을 끔·칼끝 각도 아래·칼끝이 바닥 높이·이동 반대쪽, 불똥, 멈추면 몸이 서고 검을 듦 |
| `TopDown.Content.GroundDecorator` | 잔디·꽃이 깔림, 고정 시드라 다시 만들어도 같은 수, 덤불 울타리·고목 100그루 이상, 모든 층에 메시 지정, 울타리·나무는 아레나 안에 없음, 벽 너머 바닥 포함 모든 장식에 충돌 없음 |
| `TopDown.Content.WeaponVisuals` | 검·샷건 메시 지정, 몸 메시가 VisualPivot 아래, 평소 40도, 1타 +90→-90, 복귀, 2타 -90 시작, 3타 한 바퀴 후 복귀, 샷건 표시·반동 최대·복귀·숨김, 총구가 캐릭터 앞, 탄피가 튀어나와 연기 3번 이상·바닥에서 튀고 바닥 높이에 눕기 |
| `TopDown.Content.DashSlash` | 대시 중이 아니면 없음, 대시 중 적 관통(Pawn Ignore)·끝나면 Block, 대시 중 누르면 즉시, 5틱(첫 틱 즉시 6, 0.25초에 18, 끝에 30), 1.25배 범위 안/옆/너머 판정, 바람 선 효과·바닥 직사각형 없음, 대시당 1회, 벤 틱 5번, 빈 대시 베기는 "딕" 없음 |
| `TopDown.Content.AttackFacesCursor` | 평소 이동 방향 회전, 콤보는 커서 쪽으로 돌아 그쪽 적을 맞힘·직후 이동 회전 끔, 샷건도 커서 쪽, 잠시 뒤 이동 회전 복귀, 차징 중 커서를 따라 돔, 차징 공격도 커서 쪽 |
| `TopDown.Content.Ultimate` | 처음엔 못 씀, 처치하면 적 점수만큼 게이지, ViewModel 반영, 심장 박동 곡선(두-근), 가득이면 준비, 커서 방향으로 시작·몸 회전·행동 불가·무적, 처음 1초는 커서를 따라 방향 전환·그 뒤 고정, 와이드(팔 길이 1.3배 이상)·여파까지 유지·끝난 뒤 천천히 복귀, 옥스 자세(검 축이 머리 옆, 칼끝 아래), 카메라 이동, 화면 연출 켜짐, 별빛, 기 모으는 동안 게임 소리 감소·밝은 띠가 좁아짐·무피해, 찌르기 직전 무음·띠가 칼날 방향으로 좁음·파칭, 2초에 찌르기(소리 복귀 시작)(선 위 가까운·화면 밖 적 150, 옆 220 무사, 소닉붐 고리, 내지르기, 별빛 사라짐), 0.5초 뒤 풍압(선 위 +80, 옆 220 80, 700 무사, 화면 연출 걷힘), 0.35초 뒤 여파(선 위·옆 220 +40, 파인 바닥 잔상 1개, 파편 3곳 이상), 끝나면 대기·행동 가능·카메라·화면·소리 복귀·게이지 비움 |
| `TopDown.Feedback.AssetsWired` | 사운드·산탄 투사체·폭발 효과·데미지 숫자·카메라 쉐이크·BGM·클릭음 연결, 피격음, BGM 루프 |

- 입력 테스트는 일시정지 매핑(ESC, P → IA_Pause)과 `bTriggerWhenPaused`, 컨트롤러의 `PauseAction`까지 검사한다.
- 공용 도우미(`FScopedTestWorld` 등)는 `Tests/TopDownTestHelpers.h`에 있다.

- 입력 테스트를 추가한 이유: 처음에 IMC 매핑을 deprecated 배열 `Mappings`에 넣었다. 그래서 런타임 매핑이 0개였고, 플레이 테스트에서 회전 외의 입력이 모두 동작하지 않았다. 다른 테스트들은 행동 함수를 직접 호출하기 때문에 이 문제를 잡지 못했다.
