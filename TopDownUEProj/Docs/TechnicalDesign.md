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
- GameMode의 `DefaultPawnClass`와 `PlayerControllerClass` 지정: 2단계
- 적 스폰과 `RegisterEnemy` 호출: 3단계
