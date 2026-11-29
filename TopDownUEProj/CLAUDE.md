# CLAUDE.md — TopDownUEProj

UE 5.8 C++ 소형 탑다운 게임 (MVP). 상세 기획·설계 결정과 그 이유는 `HANDOFF.md`가 기준 문서다. 이 파일은 작업할 때 매번 지켜야 할 규칙만 담는다.

## 작업 규칙
- 대화, 코드 주석, 문서는 **한국어**로 쓴다. 식별자와 기술 용어는 원문 그대로 둔다.
- 기술적 결정을 내릴 때마다 **왜 그렇게 했는지** 함께 설명한다.
- 사용자가 요청하지 않으면 다이어그램이나 시각 자료는 만들지 않는다.
- **MVP 범위**를 지킨다. 설정, 저장, 보스, 상점, 버프, 웨이브, GAS는 넣지 않는다.
- 패키징 용량 **500MB 이하**를 유지한다. 에셋이나 플러그인을 추가할 때는 용량 영향을 함께 말한다.
- 단계가 끝날 때마다 `Docs/`의 관련 문서를 같이 갱신한다. 문서를 마지막에 몰아서 쓰지 않는다.

## 경로와 빌드
- 프로젝트: `D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject`
- 엔진: `D:\Unreal\Epic Games\UE_5.8`
- 게임 모듈: `TopDownUEProj` 하나만 둔다 (`Source/TopDownUEProj`).
- 에디터 빌드:
  ```
  & "D:\Unreal\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" TopDownUEProjEditor Win64 Development -Project="D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject" -WaitMutex
  ```
- 헤더를 바꾸거나 `UCLASS`/`UPROPERTY`/`UFUNCTION`을 추가했다면 Live Coding을 쓰지 않는다. 사용자에게 에디터를 꺼 달라고 요청한 뒤 전체 빌드를 한다. Live Coding은 리플렉션 변경을 제대로 반영하지 못하기 때문이다.
- 빌드 출력은 파이프로 필터링하지 말고 `*> 로그파일`로 전부 저장한 뒤 `error|warning|Result:`로 검색한다. 에러 원문은 UBT의 `Log.txt`에 남지 않는다.
- 빌드가 실패하면 에러 원문을 보여주고 원인을 설명한다.
- 게임 모듈은 Unity 빌드를 끈 상태다(`bUseUnity = false`). 파일마다 익명 네임스페이스에 같은 이름의 상수를 두는 패턴이 Unity 묶음에서 충돌했기 때문이다.
- 헤더는 모듈 루트 기준 경로로 include한다 (예: `#include "Combat/HealthComponent.h"`). `Build.cs`의 `PublicIncludePaths.Add(ModuleDirectory)`가 이 경로를 가능하게 한다.
- Shipping 패키징 (에디터를 끈 상태, 약 11분 걸림). 출력은 `D:\Unrealrepos\TopDownProj\Build`(git 제외). 측정 결과는 `Docs/SizeReport.md`에 기록한다:
  ```
  & "D:\Unreal\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -archive -archivedirectory="D:\Unrealrepos\TopDownProj\Build" -map=/Game/Maps/L_Baseline -unattended -utf8output
  ```
- git 루트는 상위 폴더 `D:\Unrealrepos\TopDownProj`다.
- 자동화 테스트 (에디터를 끈 상태, 코드를 바꾸면 빌드 후 실행). 로그는 `-Encoding UTF8`로 읽고 `Test Completed`로 검색한다. 테스트 월드 구성 시 주의점은 `Docs/TechnicalDesign.md`의 "자동화 테스트" 절에 있다:
  ```
  & "D:\Unreal\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject" -ExecCmds="Automation RunTests TopDown.; Quit" -unattended -nopause -nullrhi -nosplash -NoSound -log -abslog="<로그 경로>"
  ```
- PIE에서 MCP(SlateInspector `PressKey` 등)로 흉내 낸 키/마우스 입력은 게임 입력까지 전달되지 않는다. 로직 검증은 자동화 테스트로 한다.
- `-ExecCmds`에 여러 명령을 `;`로 이어 붙이지 않는다. 앞 명령(예: `Log ...`)이 뒤를 전부 인자로 먹어서 테스트도 `Quit`도 실행되지 않고 무한 대기한다. 로그 상세도는 `-LogCmds="LogTopDown Verbose"`로 따로 넘긴다. 헤드리스 실행에는 항상 timeout을 건다.
- 게임 로그 카테고리는 `LogTopDown`이다 (`TopDownUEProj.h`). `LogTemp`는 쓰지 않는다.
- PIE에서 에디터 창이 백그라운드이면 초당 3프레임으로 제한된다("max tick rate 3"). MCP로 PIE를 관찰할 때는 시간이 느리게 흐르는 것을 감안한다.

## 코딩 규칙
- 언리얼 접두사: `A`(Actor), `U`(UObject/Component), `F`(struct), `E`(enum), `I`(interface), `T`(template). 블루프린트 에셋은 `BP_`, 위젯은 `WBP_`, DataAsset은 `DA_`, 머티리얼은 `M_`/`MI_`, Niagara는 `NS_`, 사운드는 `MS_`(MetaSound)/`SW_`, 맵은 `L_`를 붙인다.
- 폴더는 기능별로 나눈다: `Character/`, `Combat/`, `Enemy/`, `Item/`, `Game/`, `UI/`. C++ 소스와 `Content/` 둘 다 같은 기준을 쓴다.
- UObject 참조는 `UPROPERTY()`로 잡는다. 그래야 GC가 참조를 추적한다. 약한 참조가 필요하면 `TWeakObjectPtr`를 쓴다.
- 상속은 `ATopDownCharacterBase` 한 단계까지만 둔다. 나머지 기능은 `UActorComponent` 조합으로 만든다.
- 피격은 `ApplyPointDamage` → `TakeDamage`로만 처리한다. `IDamageable` 같은 인터페이스는 만들지 않는다.
- 상태 변화는 델리게이트로 알린다 (`OnHealthChanged`, `OnDeath`, `OnKillCountChanged`).
- Onion 계층, 순수 C++ Domain 계층, DI 컨테이너, 다중 모듈은 쓰지 않는다. 이유는 HANDOFF.md 3-1에 있다.

## C++ / BP 역할 구분
- **C++**: 로직과 구조 (컴포넌트, 캐릭터, GameMode/GameState, PlayerController, AI, DamageType, ViewModel)
- **BP / DataAsset**: 수치, 이펙트, 사운드, UI 레이아웃. 튜닝 값은 `EditDefaultsOnly`나 DataAsset으로 노출해서 코드를 고치지 않고도 조정할 수 있게 한다.
- **UI**: MVVM (UMG Viewmodel). `UHUDViewModel`만 둔다. 위젯에는 로직을 넣지 않는다. 단, HP바 지연 감소 같은 화면 연출은 위젯에서 처리한다.
- **사용자가 직접 하는 일**: UMG 레이아웃 마무리, 플레이 테스트와 손맛 조정

## Unreal MCP 사용
- 서버: `http://127.0.0.1:8000/mcp` (에디터가 켜져 있어야 함). 실험 기능이라 일부 툴은 동작하지 않을 수 있다.
- `call_tool`을 호출할 때 `toolset_name`에는 전체 이름(예: `editor_toolset.toolsets.scene.SceneTools`)을 넣는다. `tool_name`에는 접두사 없이 짧은 이름(예: `find_actors`)을 넣는다.
- MCP로 하는 일: C++ 클래스를 상속한 BP 생성, 레벨에 액터 배치, 프로퍼티 설정, 로그 확인
- 에셋을 저장하거나 삭제하기 전에는 대상을 먼저 확인한다.
- 여러 MCP 호출은 `ProgrammaticToolset.execute_tool_script`(샌드박스 Python)로 묶어서 실행한다. 왕복 횟수가 크게 준다.
- MCP로 배열/구조체 프로퍼티를 바꿀 때 기존 항목을 바꾸면서 크기도 바꾸면 거부된다("insertion points are ambiguous"). 기존 항목은 `get_properties`로 읽은 값 그대로 두고 뒤에 추가한다. 중첩 구조체(폰트, 스타일)는 읽고 → 고치고 → 통째로 쓴다.
- 메뉴 같은 UI 버튼은 SlateInspector `Snapshot`으로 ref를 찾아 `Click`하면 PIE에서도 동작한다(게임 입력과 달리 UI 이벤트라서).
- MCP `MaterialInstanceTools.set_parent`는 패키지를 dirty로 표시하지 않아 저장이 건너뛰어진다. MI 부모는 `ObjectTools.set_properties`로 `parent`를 쓰고 저장한다. MCP 편집 뒤에는 `is_dirty`나 파일 수정 시각으로 저장됐는지 확인한다.
- MCP `list_properties`에는 deprecated 프로퍼티도 함께 나온다. 값을 넣기 전에 엔진 헤더에서 `UE_DEPRECATED`인지 확인한다. 예: IMC는 `mappings`(5.7 deprecated)가 아니라 `defaultKeyMappings.mappings`에 넣어야 런타임에 적용된다.

## 문서 (`Docs/`, Markdown)
GDD, 기술 설계서, 시스템별 문서, 소스 레퍼런스, 용량 리포트(`Docs/SizeReport.md`), 빌드/패키징 가이드, 개발 일지

## 진행 단계
0. 프로젝트 셋업, MCP, 용량 기준선 측정, CLAUDE.md ✅
1. C++ 핵심 구조 (HealthComponent, 캐릭터 베이스, GameMode, DamageType) ✅
2. 플레이어 ✅ → 3. 적 2종과 AI ✅ → 4. 회복 아이템 ✅ → 5. UI ✅ → 6. 사운드/이펙트 ✅ → 7. 폴리싱/최종 패키징 ✅ → 8. 문서 마무리 ✅
- 남은 일은 사용자 몫이다: UMG 레이아웃 마무리, 플레이 테스트와 손맛 조정, 플레이어 경직·대시 무적 여부 결정.
