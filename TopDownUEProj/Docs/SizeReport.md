# 용량 리포트

목표: Windows Shipping 패키지 **500MB 이하**

## 1. 측정 방법
- 빌드 구성: Shipping, Win64, pak/IoStore 압축 사용, 쿡 대상 맵만 지정
- 측정 대상
  - **전체**: 패키지 출력 폴더(`Windows/`) 전체 크기. 배포 용량 기준
  - **콘텐츠**: `TopDownUEProj/Content/Paks/` 아래 `.pak` + `.utoc` + `.ucas` 합계. 쿡된 에셋 크기
  - **실행 파일**: `TopDownUEProj/Binaries/Win64/TopDownUEProj-Win64-Shipping.exe`. 엔진 코드와 게임 코드 크기
- 측정 명령 (PowerShell, `<출력폴더>`를 실제 경로로 바꿔서 실행):
  ```powershell
  $root = "<출력폴더>\Windows"
  "{0:N1} MB  전체" -f ((Get-ChildItem $root -Recurse -File | Measure-Object Length -Sum).Sum / 1MB)
  "{0:N1} MB  콘텐츠(Paks)" -f ((Get-ChildItem "$root\TopDownUEProj\Content\Paks" -File | Measure-Object Length -Sum).Sum / 1MB)
  "{0:N1} MB  실행 파일" -f ((Get-Item "$root\TopDownUEProj\Binaries\Win64\TopDownUEProj-Win64-Shipping.exe").Length / 1MB)
  ```

## 2. 기준선 (빈 프로젝트)

| 날짜 | 맵 | 전체 | 전체(.pdb 제외, 배포 기준) | 콘텐츠(Paks) | 실행 파일 | 비고 |
|---|---|---|---|---|---|---|
| 2026-11-29 | `L_Baseline` (Basic 템플릿) | 685.5 MB | **476.6 MB** | 256.0 MB | 158.2 MB | 렌더링 설정은 프로젝트 생성 기본값 |

구성 상세:

| 항목 | 크기 | 설명 |
|---|---|---|
| `TopDownUEProj-Win64-Shipping.pdb` | 208.9 MB | 디버그 심볼. **배포물이 아니므로 예산에서 뺀다**. 크래시 분석용으로 따로 보관 |
| `TopDownUEProj-Win64-Shipping.exe` | 158.2 MB | 엔진과 게임 코드가 정적 링크됨 |
| 그 밖의 `Binaries/Win64` DLL | 약 27.5 MB | |
| `Content/Paks` (`.ucas` 241.7 + `.pak` 10.9 + global 3.2) | 256.0 MB | 이 중 **약 198 MB가 셰이더 바이트코드**. 쿡된 에셋 자체는 약 10 MB (폰트 4.5 MB 포함) |
| `Engine/Plugins/NNE` | 16.5 MB | 신경망 추론 런타임. 기본 활성 플러그인 |
| `Engine/Binaries/ThirdParty` | 12.7 MB | |
| `Engine/Content/SlateDebug` | 5.1 MB | |

분석:
- 빈 맵인데 콘텐츠가 256 MB인 이유는 **셰이더**다. 현재 설정은 DX12 SM6과 DX11 SM5 **두 가지 셰이더 포맷**을 동시에 쿡하고, 하드웨어 레이트레이싱(`r.RayTracing=True`), Lumen, Nanite, SkinCache 셰이더 변형까지 모두 컴파일한다.
- 기준선이 이미 476.6 MB라서, 이대로면 **게임 콘텐츠에 쓸 수 있는 여유가 약 23 MB**뿐이다. 렌더링 설정 정리가 필수다.

측정 당시 조건:
- 플러그인: ModelContextProtocol, AllToolsets, ModelingToolsEditorMode(이상 에디터 전용), ModelViewViewModel
- `r.Nanite.ProjectEnabled=True`, `r.DynamicGlobalIlluminationMethod=1`(Lumen), `r.Lumen.HardwareRayTracing=True`, `r.RayTracing=True` (프로젝트 생성 기본값)
- 셰이더 포맷: `PCD3D_SM6`(DX12), `PCD3D_SM5`(DX11)
- 빌드 명령: `RunUAT BuildCookRun -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -archive -map=/Game/Maps/L_Baseline`. 소요 시간 11분, 경고 0개

## 3. 예산

기준선 279.5 MB, 남은 예산 220.5 MB (초안. 단계마다 측정해서 조정한다)

| 항목 | 예산 | 현재 | 메모 |
|---|---|---|---|
| 엔진/기준선 | 279.5 MB | 279.5 MB | 렌더링 정리와 NNEDenoiser 제거 후 |
| 게임 코드와 추가 셰이더 | 30 MB | — | 우리 머티리얼과 Niagara의 셰이더 변형 포함 |
| 메시/머티리얼 | 20 MB | — | 기본 도형과 low-poly, 텍스처 최소화 |
| 사운드 | 25 MB | — | BGM OGG 1~2곡 (곡당 약 5~10 MB) + MetaSound |
| 이펙트 (Niagara) | 10 MB | — | 스프라이트와 메시 파티클만 |
| UI (폰트, 아이콘) | 10 MB | — | 한글 폰트를 넣으면 크므로 서브셋 사용 검토 |
| 여유분 | 125.5 MB | — | |
| **합계** | **500 MB** | | |

## 4. 측정 기록

| 날짜 | 단계 | 전체 | 콘텐츠 | 변화 | 원인 / 메모 |
|---|---|---|---|---|---|
| 2026-11-29 | 0단계 기준선 | 476.6 MB (.pdb 제외) | 256.0 MB | — | 셰이더 약 198 MB가 대부분 |
| 2026-11-29 | 0단계 렌더링 정리 | **412.3 MB** (.pdb 제외) | 191.7 MB | **−64.3 MB** | DX11 SM5 제거, HW RT/패스 트레이싱/Lumen/Nanite/VSM/거리장 끔. 셰이더 아카이브 198 → 93 MB |
| 2026-11-29 | 0단계 NNEDenoiser 끔 | **279.5 MB** (.pdb 제외) | 93.3 MB | **−132.8 MB** | 디노이저 모델(Paks −98.4 MB), onnxruntime.dll −16.5 MB, 플러그인 모듈 −17.9 MB |
| 2026-11-29 | **7단계 최종** (L_MainMenu + L_Arena) | **279.9 MB** (.pdb 제외) | 93.5 MB | **+0.4 MB** | 게임 코드·머티리얼 5개·위젯·합성 사운드 11개 전부 포함. exe 158.2 MB(변화 없음). 경고 0, 패키지 실행 25초 크래시 없음 |
| 2026-11-30 | 폴리싱 반영 빌드 (필살기·용오름·탄피·메뉴 연출) | **283.7 MB** (.pdb 제외) | 97.2 MB | **+3.8 MB** | 새 머티리얼(M_PP_UltFocus, M_GroundScar, M_BladeSwirl, M_UIMenuShade 등)의 셰이더와 합성 사운드·BP가 대부분. exe 158.4 MB(+0.2). .pdb 포함 499.7 MB. 메인 메뉴 시작 버튼 버그(짧은 맵 이름이 배경 맵 사본으로 해석됨) 고친 뒤 다시 패키징 |

### 최종 결과 해석
- 게임 전체가 기준선 대비 **0.4 MB**만 늘었다. 예산 500 MB 대비 **220 MB 여유**.
- 이유: 기본 도형 메시만 쓰고 텍스처가 없음, 이펙트를 Niagara 대신 메시/머티리얼로 만듦(파티클 셰이더 없음), 사운드가 22kHz 모노 합성 WAV(합계 약 0.3 MB), 머티리얼 5개가 모두 단순한 파라미터 머티리얼.
- 3절 예산표의 사운드(25 MB)·이펙트(10 MB) 항목은 거의 쓰지 않았다. 나중에 실제 BGM(OGG)이나 폰트를 넣어도 여유가 충분하다.
- 출력: `Paks` — `TopDownUEProj-Windows.ucas` 79.9 MB, `.pak` 10.3 MB, `global.ucas` 3.2 MB. 쿡+패키징 132초(코드·셰이더 캐시 재사용).

### 렌더링 정리 후 콘텐츠 내역 (IoStore 목록 기준, 압축 전 크기)
| 항목 | 크기 | 메모 |
|---|---|---|
| `Engine/Plugins/NNE/NNEDenoiser` | 98.4 MB | 패스 트레이싱용 신경망 디노이저 모델. 패스 트레이싱을 끈 뒤로는 쓰지 않음 → **제거 후보** |
| ShaderCode | 56.0 MB | 이미 압축된 상태로 저장됨 |
| `Engine/Content/EngineSky/VolumetricClouds` | 9.6 MB | Basic 템플릿 맵의 VolumetricCloud 때문. 실제 게임 맵에서 쓰지 않으면 빠짐 |
| 그 밖의 엔진 기본 에셋 | 약 13 MB | 폰트, 기본 머티리얼, 노이즈 텍스처 |
| 실행 시 함께 배포되는 `Engine/Plugins/NNE` 바이너리 | 16.5 MB | 위 NNE 플러그인의 런타임 DLL |

### NNEDenoiser 비활성화 후 (현재 기준선)
| 항목 | 크기 |
|---|---|
| **배포 기준 (.pdb 제외)** | **279.5 MB** |
| `Binaries/Win64` (exe 158.0 MB 포함) | 167.8 MB |
| `Content/Paks` | 93.3 MB |
| `Engine/Binaries/ThirdParty` | 12.7 MB |
| `Engine/Content/SlateDebug` | 5.1 MB |

## 5. 최적화 기법 (적용한 것만 기록)
- Starter Content를 넣지 않음
- 에디터 전용 플러그인(MCP, Toolsets)을 `TargetAllowList: Editor`로 제한. 이유: Shipping에 들어가면 용량이 늘고, 인증 없는 서버 코드가 게임에 포함됨
- 기준선 맵을 Open World 템플릿 대신 Basic 템플릿으로 사용. 이유: 랜드스케이프, World Partition, HLOD가 기준선을 부풀림
- 디버그 심볼(`.pdb`, 208.9 MB)은 배포 용량에서 제외. 크래시 분석용으로 따로 보관
- **렌더링 설정 정리 (−64.3 MB)** — `DefaultEngine.ini`
  - DX11 `PCD3D_SM5` 셰이더 포맷 제거, DX12 SM6만 쿡. 이유: 셰이더를 두 벌 쿡하고 있었음
  - `r.RayTracing`, `r.Lumen.HardwareRayTracing`, `r.PathTracing` = False. 이유: 탑다운 MVP에서 쓰지 않는 RT 셰이더 변형 제거
  - `r.DynamicGlobalIlluminationMethod=0`, `r.ReflectionMethod=2`(SSR). 이유: 실시간 GI는 이 규모에 과함
  - `r.Nanite.ProjectEnabled=False`, `r.Shadow.Virtual.Enable=0`(CSM). 이유: low-poly 메시에는 Nanite가 얻는 게 없음. VSM은 Nanite 없이는 비효율적
  - `r.GenerateMeshDistanceFields=False`. 이유: 거리장의 주 사용처인 Lumen을 끔
  - 대가: GI가 없어서 그늘이 SkyLight 환경광에만 의존함. 플레이 테스트 때 SkyLight 강도로 보정할 예정
- **NNEDenoiser 플러그인 끔 (−132.8 MB)** — `.uproject`에서 `"Enabled": false`
  - 엔진 기본 활성 플러그인. 패스 트레이싱용 신경망 디노이저 모델과 의존 플러그인 NNERuntimeORT(onnxruntime.dll)가 함께 배포되고 있었음
  - 패스 트레이싱을 껐으므로 쓸 곳이 없음
