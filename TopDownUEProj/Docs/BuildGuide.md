# 빌드·패키징·테스트 가이드

경로 기준: 엔진 `D:\Unreal\Epic Games\UE_5.8`, 프로젝트 `D:\Unrealrepos\TopDownProj\TopDownUEProj`, git 루트 `D:\Unrealrepos\TopDownProj`.

## 1. 에디터 빌드
헤더나 `UCLASS`/`UPROPERTY`/`UFUNCTION`을 바꿨다면 에디터를 끄고 전체 빌드한다(Live Coding은 리플렉션 변경을 제대로 반영하지 못한다).
```powershell
& "D:\Unreal\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" TopDownUEProjEditor Win64 Development -Project="D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject" -WaitMutex *> build.log
Select-String build.log -Pattern "error|warning|Result:"
```
- 출력은 파이프로 거르지 말고 파일에 전부 저장한 뒤 검색한다. 에러 원문은 UBT `Log.txt`에 남지 않는다.

## 2. 자동화 테스트 (39개, 에디터를 끈 상태)
```powershell
& "D:\Unreal\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject" -ExecCmds="Automation RunTests TopDown.; Quit" -unattended -nopause -nullrhi -nosplash -NoSound -log -abslog="autotest.log"
Get-Content autotest.log -Encoding UTF8 | Select-String "Test Completed|TEST COMPLETE"
```
- 로그는 UTF-8로 읽는다(한글 메시지).
- `-ExecCmds`에 다른 명령을 `;`로 붙이지 않는다(앞 명령이 뒤를 먹어 무한 대기). 로그 상세도는 `-LogCmds="LogTopDown Verbose"`.
- 에디터 안에서는 Session Frontend › Automation에서 `TopDown.`으로 실행할 수 있다.

## 3. Shipping 패키징 (에디터를 끈 상태, 약 10분)
```powershell
& "D:\Unreal\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="D:\Unrealrepos\TopDownProj\TopDownUEProj\TopDownUEProj.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -archive -archivedirectory="D:\Unrealrepos\TopDownProj\Build" -map=/Game/Maps/L_MainMenu+/Game/Maps/L_Arena -unattended -utf8output
```
- 결과: `D:\Unrealrepos\TopDownProj\Build\Windows\TopDownUEProj.exe` (git에서 제외됨)
- 시작 맵은 `L_MainMenu`(DefaultEngine.ini `GameDefaultMap`), 쿡 대상은 `L_MainMenu`, `L_Arena`(DefaultGame.ini `MapsToCook`).
- 용량 측정 명령과 기록은 `Docs/SizeReport.md`.

## 4. 에디터에서 플레이
- 에디터 시작 맵은 `L_Arena`. Play를 누르면 바로 아레나에서 시작한다.
- 메인 메뉴부터 보려면 `Content/Maps/L_MainMenu`를 열고 Play.
- PIE에서는 ESC가 플레이 종료다. 일시정지는 **P**로 시험한다.
- 판정 범위를 눈으로 보려면 `BP_PlayerCharacter`의 `bDrawDebugAttacks`를 켠다(Shipping에서는 동작 안 함).

## 5. MCP (Claude Code ↔ 에디터)
- 에디터 콘솔: `ModelContextProtocol.StartServer` (또는 Editor Preferences › Model Context Protocol › Auto Start Server). 명령줄로 켤 때는 `-ExecCmds="ModelContextProtocol.StartServer"`.
- 서버: `http://127.0.0.1:8000/mcp` (인증 없음 — localhost 밖으로 노출하지 않는다).

## 6. 오디오 다시 만들기
```powershell
.\Tools\SynthAudio.ps1 -OutDir <임시폴더>
# import json: {"ImportGroups":[{"GroupName":"Audio","Filenames":[...wav 경로...],"DestinationPath":"/Game/Audio","bReplaceExisting":true}]}
& "...\UnrealEditor-Cmd.exe" "<uproject>" -run=ImportAssets -importsettings="<json>" -nosourcecontrol -unattended -nullrhi
```
- `SW_BGM_Loop`는 다시 가져온 뒤 `bLooping`을 켠다.
