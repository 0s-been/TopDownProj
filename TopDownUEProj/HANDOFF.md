# 프로젝트 인계 문서 — UE 5.8 소형 탑다운 게임 (MVP)

> 이전 대화에서 정한 내용을 정리한 문서입니다. 이 문서를 기준으로 작업을 이어가 주세요.

## 0. 작업 규칙 (사용자 선호)
- 대화와 코드 주석은 **한국어**로 작성
- 기술적 결정마다 **"왜 그렇게 했는지"** 를 함께 설명 (사용자가 이유를 중요하게 생각함)
- 명시적으로 요청하지 않으면 다이어그램이나 시각 자료는 만들지 않음 (토큰 절약)
- **MVP 수준**으로, 불필요한 기능은 넣지 않음

## 1. 프로젝트 목표
- 엔진: **Unreal Engine 5.8**, C++ 프로젝트 (C++ + 블루프린트 함께 사용)
- 패키징 용량 **500MB 이하**
- 작은 게임이지만 게임에 필요한 기본 요소(플레이어, 적, 아이템, 전투, UI, 사운드, 이펙트)를 모두 갖춤
- **개발 문서 세트**도 함께 만듦: 기획, 시스템 설명, 소스 설명, 구조 설명 등
- Claude Code를 UE 5.8 공식 **Unreal MCP**로 에디터에 연결해서 작업

## 2. 확정된 게임 사양
- **시점**: 탑다운
- **진행 방식**: 가장 단순한 형태. 적이 계속 스폰되고, 플레이어 HP가 0이 되면 게임 오버. 점수는 처치 수만 HUD에 표시
- **플레이어**
  - WASD 이동, 머리(조준) 방향은 마우스 커서를 따라감
  - 좌클릭: 근접 기본 공격 (**전방 반원 범위**)
  - 우클릭: 샷건처럼 부채꼴 범위로 산탄 발사
  - Shift: 짧은 순간 대시
- **적**: 근거리형, 원거리형 2종
- **아이템**: 회복 아이템 1종
- **전투**: 데미지 계산, 히트 판정, 넉백, 무적 프레임, 데미지 넘버
- **타격감**: 게임 전체는 MVP 수준이지만 **전투 타격감만 디테일을 더 줌** (세부는 3-2 섹션)
  - 히트 플래시
  - 경직
  - 아주 약한 넉백
  - 아주 미세한 카메라 쉐이크
  - HP바 지연 감소: 깎일 부분을 먼저 빨간색으로 표시한 뒤, 잠시 후 빠르게 줄어듦
- **UI**: 메인 메뉴, HUD, ESC 일시정지(재개/종료), 게임 오버(재시작/메인 메뉴)
- **사운드와 이펙트**: 넣음 (가볍게)
- **넣지 않는 것**: 설정, 저장, 보스, 상점, 버프, 웨이브 시스템, GAS

## 3. 구현 방향과 그 이유
- **조준**: `GetHitResultUnderCursor`로 커서가 가리키는 바닥 지점을 구하고, 캐릭터의 Yaw만 그쪽으로 회전. `bOrientRotationToMovement`는 끔 (켜두면 이동 방향 회전과 조준 회전이 서로 충돌함)
- **근접 공격**: 플레이어 주변 원형 범위 안의 적을 찾은 뒤, 정면 방향과의 내적(Dot)이 0 이상인 적만 맞게 해서 전방 반원 판정을 만듦
- **산탄**: 투사체 대신 부채꼴 각도를 나눠 **라인 트레이스 N발(히트스캔)**. 판정이 정확하고 가벼우며 액터가 생성되지 않음. 탄이 날아가는 모습은 Niagara로만 연출
- **원거리 적의 탄**: 플레이어가 피할 수 있어야 하므로 `AProjectile` 액터(ProjectileMovement 컴포넌트) 사용
- **데미지 전달**: 엔진 표준 흐름인 `UGameplayStatics::ApplyPointDamage` → `TakeDamage` 사용. 맞은 방향 정보가 같이 넘어오므로 넉백 방향을 따로 계산할 필요가 없음. 넉백 세기는 커스텀 `UDamageType`에 보관
- **무적 프레임**: `UHealthComponent`가 피격 후 일정 시간 데미지를 무시. 대시 중 무적 여부는 플레이 테스트 후 결정
- **일시정지**: `SetGamePaused`를 호출하고 입력 모드를 UI로 전환. ESC 입력은 일시정지 중에도 동작하도록 설정 (Enhanced Input의 "Trigger When Paused")
- **GAS를 쓰지 않는 이유**: 이 규모에서는 과하게 무거움. 직접 만든 가벼운 컴포넌트 구조로 처리하고, 이 판단 자체를 문서에 설계 근거로 남김
- **역할 분담 원칙**: 로직과 구조는 C++, 데이터와 연출(수치, 이펙트, 사운드, UI 레이아웃)은 BP와 DataAsset

## 3-2. 타격감 구현 방향
타격감은 `UHitReactionComponent`가 맡습니다. HP 규칙은 `UHealthComponent`, 피격 연출은 `UHitReactionComponent`로 책임을 나누는 이유는, HP 규칙과 연출은 바뀌는 이유가 다르기 때문입니다. 컴포넌트 조합 원칙과도 맞습니다. HitReactionComponent는 HealthComponent의 피격 델리게이트를 구독해서 동작합니다.

- **히트 플래시**: 모든 캐릭터가 마스터 머티리얼 하나를 공유하고, 여기에 `HitFlash` 스칼라 파라미터(이미시브를 흰색으로 섞는 값)를 둡니다. 피격되면 Dynamic Material Instance의 값을 1로 올렸다가 약 0.1초 동안 0으로 내립니다. 머티리얼 하나로 모든 캐릭터에 적용되고 텍스처도 필요 없어 용량에 영향이 없습니다.
- **경직**: 일정 시간(대략 0.2~0.3초) 이동과 공격을 막습니다. 적은 AIController가 이동을 멈추고 공격 판단을 건너뜁니다. 플레이어에게도 경직을 줄지는 플레이 테스트 후 결정합니다.
- **약한 넉백**: `LaunchCharacter`로 XY 평면만 짧게 밀어냅니다. 세기는 작게 둡니다.
- **미세한 카메라 쉐이크**: Perlin Noise 패턴의 `UCameraShakeBase`를 `ClientStartCameraShake`로 재생하고, 진폭은 아주 작게 합니다. 플레이어가 때릴 때와 맞을 때의 세기를 다르게 둡니다(맞을 때가 조금 더 큼).
- **수치 위치**: 넉백 세기, 경직 시간, 카메라 쉐이크 클래스와 세기는 공격 종류별로 `UTopDownDamageType`에 둡니다. 근접 공격, 산탄, 적의 탄마다 다른 타격감을 줄 수 있고, 코드 수정 없이 조정할 수 있습니다.
- **산탄 중복 처리 (중요)**: 산탄 여러 발이 한 적에 동시에 맞으면 플래시, 쉐이크, 사운드가 발 수만큼 겹칩니다. 그래서 **데미지는 발마다 적용하고, 연출은 "한 번 발사에 적 하나당 한 번"으로 묶습니다.** 발사할 때 맞은 적을 모아서, 적마다 합산한 결과로 연출을 한 번만 실행합니다. 데미지 넘버도 합산한 값을 하나만 띄웁니다.
- **무적 프레임과의 관계**: 무적 시간 중에 들어온 공격은 데미지와 연출 모두 무시합니다.
- **HP바 지연 감소**
  - 바를 두 겹으로 만듭니다. 앞쪽 바는 실제 HP를 즉시 반영하고, 뒤쪽의 빨간 바는 이전 값에 머물러 있다가 잠시(약 0.3~0.5초) 뒤 빠르게 따라 내려갑니다. 그래서 깎인 구간이 먼저 빨간색으로 보입니다.
  - ViewModel은 HP 비율(목표 값)만 가집니다. 지연과 보간은 화면 연출이므로 위젯(`WBP_HUD`)에서 처리합니다. 상태는 ViewModel, 표현은 View라는 MVVM 역할 분리를 따릅니다.
  - 회복할 때는 빨간 바 없이 바로 늘립니다.
  - 적 머리 위 HP바를 넣을지는 미정입니다.

## 3-1. 코드 아키텍처 방침 (확정)
사용자는 Unity에서 Onion Architecture(Domain / Application / Infrastructure)와 UI용 MVP 패턴을 써왔습니다. 이번 프로젝트에서는 **Onion을 쓰지 않고 언리얼에 맞는 구조로 갑니다.** 별도의 순수 C++ Domain 계층도 만들지 않습니다.

**바꾼 이유** (기술 설계서에 "Unity에서 언리얼로 오면서 구조를 바꾼 이유"로 기록할 것):
- 언리얼은 Gameplay Framework 자체가 아키텍처입니다. 역할을 의존 방향이 아니라 **생명주기와 소유권**으로 나눕니다.
- UObject는 엔진이 관리합니다(GC는 `UPROPERTY`로 참조 추적, BP 노출은 `UCLASS`/`UFUNCTION` 필요). 그래서 엔진 바깥에 계층을 따로 두면 연결 코드만 늘어납니다.
- 데미지 처리(`TakeDamage`)처럼 엔진이 이미 제공하는 흐름이 있어서, 순수 로직을 따로 분리해도 얻는 게 적습니다.

**구조 원칙**
1. **Gameplay Framework에 역할 배치**
   - GameMode: 규칙 (적 스폰, 게임 오버 판정, 재시작)
   - GameState: 판 전체 상태 (처치 수)
   - PlayerController: 입력, 조준, UI 전환
   - Character: 몸과 행동
   - HUD: UI 생성과 소유
2. **컴포넌트 조합**: 기능은 `UActorComponent`로 만들어 Actor에 붙입니다. 상속보다 조합을 우선하고, 상속은 `ATopDownCharacterBase` 한 단계만 둡니다.
3. **결합 줄이기**
   - 피격은 엔진의 `AActor::TakeDamage`를 공통 진입점으로 씁니다. 엔진이 이미 공통 인터페이스 역할을 하므로 `IDamageable` 같은 인터페이스는 따로 만들지 않습니다.
   - 상태 변화는 델리게이트로 알립니다 (`OnHealthChanged`, `OnDeath`, `OnKillCountChanged`).
4. **Subsystem**: Gameplay Framework 클래스에 맞는 자리가 없는 전역 서비스만 Subsystem으로 만듭니다. 이번 MVP에서는 없을 가능성이 큽니다. 필요해질 때만 추가합니다.
5. **데이터 분리**: 수치는 DataAsset(`UEnemyData`, 플레이어 수치)에 두고, 연출은 BP에 둡니다.
6. **DI 컨테이너 없음**: 필요한 객체는 Component/Subsystem 조회나 GameMode/GameState 접근으로 얻습니다.
7. **UI는 MVVM (UMG Viewmodel 플러그인)**
   - `UHUDViewModel`이 HP, 최대 HP, 처치 수를 FieldNotify 프로퍼티로 갖습니다. HealthComponent와 GameState의 델리게이트를 구독해서 값을 갱신합니다.
   - HUD 위젯은 ViewModel에 바인딩만 하고, 로직은 넣지 않습니다.
   - 메인 메뉴, 일시정지, 게임 오버는 버튼뿐이라 ViewModel 없이 PlayerController 함수를 호출합니다. 데미지 넘버도 ViewModel 없이 단순 위젯으로 만듭니다.
   - MVP 대신 MVVM을 쓰는 이유: 엔진이 바인딩을 지원하므로, Presenter가 View를 직접 갱신하는 코드를 줄일 수 있습니다.
8. **모듈과 폴더**: 게임 모듈은 하나만 둡니다. 모듈을 여러 개로 나누고 `Build.cs`로 의존 방향을 강제하는 방식은 MVP 규모에 과하므로 쓰지 않고, 이 판단도 문서에 남깁니다. 폴더는 기능별로 나눕니다 (`Character/`, `Combat/`, `Enemy/`, `Item/`, `Game/`, `UI/`).

## 4. C++ 클래스 초안
- `UHealthComponent`: HP, 무적 시간, `OnHealthChanged`/`OnDeath` 델리게이트. 플레이어와 적이 같이 사용
- `UHitReactionComponent`: 히트 플래시, 경직, 넉백, 카메라 쉐이크 요청. HealthComponent의 피격 델리게이트를 구독
- `ATopDownCharacterBase`: 공통 기반 클래스. HealthComponent와 HitReactionComponent 보유
  - `APlayerCharacter`: 이동, 조준, 근접 공격, 산탄, 대시
  - `AEnemyBase`: 공통 적 클래스. 근거리/원거리 수치는 `UEnemyData`(DataAsset)로 구분하고, 공격 방식만 파생 클래스나 BP에서 정의
- `AEnemyAIController`와 Behavior Tree: 추적 → 사거리 안에 들어오면 공격
- `AProjectile`: 원거리 적의 탄
- `AHealthPickup`: 겹치면 회복
- `ATopDownGameMode`: 적 스폰, 게임 오버 판정, 재시작
- `ATopDownGameState`: 처치 수, `OnKillCountChanged` 델리게이트
- `ATopDownPlayerController`: Enhanced Input, 커서 조준, 일시정지, UI 전환 함수
- `ATopDownHUD`: 위젯과 ViewModel 생성, 소유
- `UTopDownDamageType`: 넉백 세기, 경직 시간, 카메라 쉐이크 클래스와 세기 (공격 종류별 서브클래스)
- UI: `UHUDViewModel` (MVVM), 위젯은 `WBP_MainMenu`, `WBP_HUD`, `WBP_Pause`, `WBP_GameOver`, `WBP_DamageNumber`. 레이아웃은 BP에서 구성하고, C++ 기반 위젯 클래스는 꼭 필요할 때만 만듦

## 5. 용량 관리 방침
- Starter Content를 넣지 않고, 쓰지 않는 플러그인은 끔
- 메시는 엔진 기본 도형이나 low-poly 메시에 머티리얼 인스턴스로 색만 바꿔서 사용. 텍스처는 최소화
- 효과음은 MetaSound로 절차적으로 만들고, BGM은 OGG 한두 곡만
- Niagara는 단순한 스프라이트와 메시 파티클만 사용
- Shipping 빌드, pak 압축, 쿡할 맵만 지정. 필요하면 Nanite/Lumen을 끔
- 빈 프로젝트를 먼저 패키징해서 용량 기준선을 잰 다음, 그 기준으로 예산을 관리

## 6. MCP 설정 (Epic 공식 Unreal MCP, UE 5.8 실험 기능)
1. Edit › Plugins에서 **Unreal MCP**와 **All Toolsets**를 켜고 재시작 (Toolset Registry는 자동으로 켜짐)
2. Editor Preferences › General › Model Context Protocol › **Auto Start Server**를 켜거나, 콘솔에 `ModelContextProtocol.StartServer` 입력. 서버 주소: `http://127.0.0.1:8000/mcp`
3. 콘솔에 `ModelContextProtocol.GenerateClientConfig ClaudeCode` 입력 → 프로젝트 루트에 설정 파일이 생성됨
4. 프로젝트 루트에서 Claude Code를 실행하고 MCP 서버 사용을 승인
- 주의: 실험 기능이라 동작하지 않는 기능이 있을 수 있음. 인증이 없으므로 localhost 밖으로 노출하지 않음

## 7. 작업 방식
- **C++**: Claude가 소스를 수정하고 `Build.bat`으로 빌드. 헤더를 바꾸거나 `UCLASS`/`UPROPERTY`를 추가할 때는 Live Coding 대신 에디터를 끄고 전체 빌드
- **MCP**: BP 생성(C++ 클래스 상속), 레벨에 액터 배치, 프로퍼티 설정
- **사용자 직접**: UMG 레이아웃 마무리, 플레이 테스트와 손맛 조정

## 8. 문서 계획 (`/Docs` 폴더, Markdown)
1. GDD: 개요, 조작, 규칙, 적과 아이템 명세
2. 기술 설계서: 아키텍처, 클래스 구조, 의존 관계, 설계 판단과 이유
3. 시스템별 문서: 전투, AI, 아이템, UI, 사운드/이펙트
4. 소스 레퍼런스: 클래스와 함수 설명 (코드 주석 기반)
5. 용량 리포트: 예산, 최적화 기법, 측정 결과
6. 빌드/패키징 가이드, 개발 일지
- 문서는 마지막에 몰아서 쓰지 않고, 각 단계를 끝낼 때마다 해당 문서를 함께 작성

## 9. 진행 단계
0. 프로젝트 생성(C++, Starter Content 없음, 템플릿 없음), Git + LFS, 빈 프로젝트 Shipping 패키징으로 용량 측정, MCP 연결 테스트, UMG Viewmodel 플러그인 활성화, `CLAUDE.md` 작성
1. C++ 핵심 구조 (HealthComponent, 캐릭터 베이스, GameMode, DamageType)
2. 플레이어 (이동, 조준, 근접 공격, 산탄, 대시)
3. 적 2종 + AI + 스폰
4. 회복 아이템
5. UI (메인 메뉴, HUD, 일시정지, 게임 오버, 데미지 넘버)
6. 사운드와 이펙트
7. 폴리싱, 용량 최적화, 최종 패키징
8. 문서 마무리

## 10. 바로 할 일
- 0단계 진행 상황 확인 (프로젝트 이름과 경로, MCP 연결 여부)
- 프로젝트 루트에 `CLAUDE.md` 작성 (위 규칙: 한국어 주석, 클래스 접두사, C++/BP 역할 구분, 문서는 `/Docs`에 저장)
- `UHealthComponent`부터 구현 시작
