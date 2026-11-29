# 소스 레퍼런스

게임 모듈 `TopDownUEProj` 하나. 폴더는 기능별(`Character/`, `Combat/`, `Enemy/`, `Item/`, `Game/`, `UI/`, `Tests/`). 각 클래스의 상세한 설계 이유는 헤더 주석과 `TechnicalDesign.md`에 있다.

## Character/
| 클래스 | 주요 멤버 | 설명 |
|---|---|---|
| `ATopDownCharacterBase` (Abstract) | `HealthComponent`, `HitReaction`, `OverheadHealth`, `DamageNumberClass`, `DeathSound`, `HandleDeath()`, `GetDamageNumberColor()` | 플레이어·적 공통. 사망 시 이동 정지·충돌 끔·HP바 숨김. 피격 시 데미지 숫자(0.05초 안은 합산) |
| `APlayerCharacter` (Abstract) | `AimAt()`, `Move()`, `MeleePressed()`/`MeleeReleased()`, `MeleeAttack()`(콤보), `ChargedAttack()`, `DashSlash()`, `GetComboIndex()`, `GetComboWindowRatio()`, `GetLastMeleeAttack()`, `GetWeaponYaw()`, `GetWeaponWorldYaw()`, `GetWeaponPitch()`, `GetRecoilAlpha()`, `IsShotgunModelShown()`, `GetShotgunAmmo()`, `CanAcceptShotgunAmmo()`, `AddShotgunAmmo()`, 이동 방향 회전 + `SetCursorTarget()`, 필살기 `Ultimate`/`UseUltimate()`/`GetUltimate()`/`GetWeaponPivotLocation()`, 대시 베기 `DashSlashRangeScale`/`DashSlashTickCount`/`DashSlashTickDuration`/`DashSlashTickSound`/`DashSlashLinesClass`/`UpdateDashSlashTicks()`/`IsDashSlashTicking()`/`GetDashSlashTicksWithHit()`, 샷건 연출 `MuzzleSmokeClass`/`ShellCasingClass`/`ShellEjectVelocity`/`GetShotgunMuzzleLocation()`/`GetLastShellCasing()`, 3타 칼날 용오름 `BladeTornadoClass`/`TornadoRadiusScale`/`TornadoDamageScale`/`GetLastBladeTornado()`, 검 궤적 `SwordTrail`/`SwordTrailLifetime`/`SwordTrailSizeRatio`/`SwordTrailShrinkPower`/`bShowSlashArc`/`SwordTipDistance`/차징 앞쪽 배율 `ChargedForwardScale`/`GetSwordTrailPointCount()`/`GetSwordTipLocation()`, 달리기 자세 `RunLeanAngle`/`RunLeanInterpSpeed`/`SwordDragYawOffset`/`DragSparkClass`/`DragSparkInterval`/`GetRunLeanAngle()`/`GetSwordDragAlpha()`, 불타는 탄약 `StartShotgunBurning()`/`IsShotgunBurning()`/`GetShotgunBurnRatio()`/`IsShotgunBurnSoundActive()`/`ShotgunBurnLoopSound`, `UpdateChargedWaves()`, `IsChargedWaveActive()`, `GetChargeZoomAlpha()`, `IsChargeMoteVisible()`, `IsChargingMelee()`, `GetMeleeChargeRatio()`, `FireShotgun()`, `Dash()`, `IsDashing()`, `CanAct()`, `GetSkillCooldownRemaining/Duration/Ratio(EPlayerSkill)` | 행동 규칙(쿨다운, 판정). 컴포넌트: `CameraBoom`, `TopDownCamera`, `MeleeRing`, `SlashArc`, `VisualPivot`(몸 기울기), `WeaponPivot`/`WeaponMesh`(검), `ShotgunPivot`/`ShotgunMesh`, `ChargeMotes`(차징 알갱이), `ShotgunAmmoWidget`(캐릭터 옆 탄 표시). 차징 수치: `ChargedFirstScale`(첫 타 = 대시 베기 범위 x 배율), `ChargedRingStep`(파도마다 커지는 폭), `ChargedWaveCount`, `ChargeRaisePitch`, `ChargeSlamPitch`, 차징 루프음 `ChargeLoopSound`/`ChargeLoopPitchStart`/`ChargeLoopPitchFull`/`IsChargeHumActive()`, 대시 이펙트 `DashDustClass`/`DashTrailClass`/`DashTrailInterval`, 조회 `GetChargedFirstLength()`/`GetChargedFirstHalfWidth()`/`GetChargedRingStep()`. 대시 베기 폭 `DashSlashHalfWidth` |
| `UUltimateComponent` | `AddCharge()`, `GetChargeRatio()`, `IsReady()`, `TryActivate()`, `Update()`, `IsActive()`, `GetPhase()`, `LocksActions()`, `OverridesWeaponPose()`, `GetWeaponWorldYaw/Pitch/Offset()`, `GetFocusWeight()`, `GetCameraOffset()`, `AreMotesVisible()`, `GetLastThrustHits/WindHits()`, `GetDuckVolume()`, `HasGlinted()`, `GetCurrentBandWidth()`, `GetVisibleInfallCount()`, `GetArmLengthScale()`, `WideArmScale`, `WideInterpSpeed`, `CameraHoldAfterAftermath`, `CameraReturnSpeed`, `AimAdjustTime`, `GetLastAftermathHits()`, `HasAftermathHappened()`, `AftermathDelay`, `Aftermath*`, `DebrisClass`, `DebrisBursts`, `ScarClass`, `AftermathSound`, `FocusFadeOutSpeed`, `DuckEyeLevel`, `DuckEyeDropTime`, `Infall*`, 수치 `ChargeRequired`, `ChargeTime`, `GlintLead`, `FocusBandStart`, `DuckSoundClass`, `DuckSilentLead`, `DuckRestoreTime`, `GlintEffectClass`, `PingSound`, `WindDelay`, `RecoverTime`, `Thrust*`, `Wind*`, `CameraShift`, `FocusMaterial`, `FocusBandWidth`, `Mote*`, 효과·사운드 클래스 | 필살기(R): 게이지, 옥스 자세, 카메라 이동, 화면 포커스(포스트 프로세스), 검으로 모이는 별빛, 찌르기·풍압 판정과 효과 |
| `EUltimatePhase` | `Idle`, `Charging`, `Released` | 필살기 진행 단계 |
| `EPlayerSkill` | `Melee`, `Shotgun`, `Dash` | UI가 쿨타임을 물을 때 |
| `EMeleeAttackKind` | `Combo1`, `Combo2`, `Spin`, `Charged`, `DashSlash` | 마지막으로 나간 좌클릭 공격 |

## Combat/
| 클래스 | 주요 멤버 | 설명 |
|---|---|---|
| `UHealthComponent` | `InitializeHealth()`, `Heal()`→실제 회복량, `GrantInvincibility()`, `GetHealthRatio()`, `IsDead()`, `IsInvincible()`, `OnHealthChanged/OnDamaged/OnDeath` | HP 규칙. 소유 액터의 `OnTakePointDamage`에 직접 연결 |
| `FDamageReceivedInfo` | `Damage`, `HitLocation`, `ShotDirection`, `DamageTypeClass`, `DamageCauser`, `InstigatedBy` | 피격 한 번의 정보 |
| `UTopDownDamageType` | `KnockbackStrength`, `StaggerDuration`, `CameraShakeClass`, `CameraShakeScale` | 공격 종류별 타격감 수치(데이터 전용) |
| `UHitReactionComponent` | `IsStaggered()`, `SetGlow()`, `GetFlashAlpha()`, `GetReactionCount()`, `MergeWindow`, `StaggerScale`, `KnockbackScale`, 휘청 `HitLeanAngle`/`HitLeanDuration`/`LeanComponentName`/`GetCurrentLeanAngle()`/`GetLeanAngleAt()`/`GetLeanDirection()`/`ApplyLean()`, 이펙트 `HitEffectClass` | 플래시·경직·넉백·쉐이크·피격음·휘청(적만)·피격 이펙트. 0.05초 안 연출 묶음 |
| `AMeshBurst` (Abstract) | `Init()`, `SpawnBurst(World, Class, Location, Direction, SizeMultiplier, Color)`(static), `GetColor()`, `GetSizeMultiplier()`, `PresetSizes`, `SpawnAlongLength`/`SpawnHalfWidth`(선을 따라 흩뿌리기), 컴포넌트 `Particles`/`AltParticles`(두 번째 색, 번갈아)/`Flash`, `Advance()`, `GetParticleCount()`, `Count`, `Lifetime`, `SpeedMin/Max`, `ConeAngle`, `UpBias`, `bFlatCone`, `Gravity`, `Drag`, `SpawnRadius/Height`, `SizeStart/End`, `Stretch`, `bAlignToVelocity`, `FlashTime`, `FlashSize` | 큐브 파티클 한 번 터뜨리기 (Niagara 대신). `BP_HitSpark`, `BP_DashDust`, `BP_DashTrail` |
| `UTopDownHitShake` | `ShakeDuration` | Perlin 카메라 쉐이크 |
| `AProjectile` (Abstract) | `InitProjectile()`, `TryDamage()` | 원거리 적 탄. 플레이어만 맞음 |
| `AShellCasing` (Abstract) | `Init(Velocity, GroundZ)`, `Advance()`, `IsResting()`, `GetBounceCount()`, `GetSmokePuffCount()`, `Gravity`, `Restitution`, `GroundFriction`, `RestSpeed`, `RestLifetime`, `BounceSound`, `SmokeTrailClass` | 샷건 탄피: 튀어나와 연기를 남기며 떨어지고 바닥에서 튄 뒤 눕는다 |
| `AShotgunPellet` (Abstract) | `InitPellet()`, `IsInBlastSector()`(static), `GetSpeed()`, `GetFlightVelocity()`, `GetBlast*()` | 산탄 한 발(탄피 모양 투사체). 적에게 맞으면 뒤쪽 부채꼴 폭발 판정 |
| `AAreaIndicator` (Abstract) | `ShowCircle()`, `ShowRect()`, `ShowRectBand()`(ㄷ자 테두리 띠: 차징 파도, 뒤 변 없음), `Dismiss()`, `Spawn()`(static), `GetShape()`, `GetMode()`, `GetProgress()` | 바닥 범위 표시: 공격 예고(차오름)와 섬광. 엘리트 예고, 내려찍기 충격, 대시 베기 궤적 |
| `EAreaShape` / `EAreaIndicatorMode` | `Circle`, `Rect`, `RectBand` / `Telegraph`, `Flash` | |
| `AShotgunBlast` (Abstract) | `Init(Apex, Direction, Radius, HalfAngle)`, `GetSparkCount()` | 부채꼴 폭발 시각 효과(충격파 + 파편). 차징 구간 충격파에도 재사용 |
| `ABladeTornado` (Abstract) | `Init(Causer, Instigator, Center, GroundZ, Radius, TotalDamage)`, `Advance()`, `GetTicksDone()`, `GetTicksWithHit()`, `GetRadius()`, `GetScarOpacity()`, `GetVisibleBladeCount()`, `GetVisibleDebrisCount()`, `TickCount`(5), `StartDelay`, `Duration`, `Height`, `Blade*`, `Funnel*`, `Debris*`, `Scar*`, `TornadoSound`, `TickHitSound` | 콤보 3타 뒤 칼날 용오름: 원 안 5틱 판정 + 칼날·바람·잔해 ISM 연출 + 바닥 회오리 자국(M_BladeSwirl) |
| `AGroundScar` (Abstract) | `Init(Start, Direction, GroundZ, Length, HalfWidth)`, `Advance()`, `GetOpacity()`, `Lifetime`, `FadeTime` | 바닥이 크게 파인 듯한 픽셀 잔상(M_GroundScar). 필살기 여파 |
| `AUltimateThrust` (Abstract) | `Init(Start, Direction, Length)`, `Advance()`, `GetRingCubeCount()`, `BeamRadius`, `CoreRadius`, `Ring*` | 필살기 찌르기(광선 + 소닉붐 고리)와 풍압(굵은 고리) 효과 |
| `AMortarShell` (Abstract) | `Launch()`, `UpdateFlight()`, `HasExploded()`, `GetTarget()`, `ArcHeightRatio`, `ExplodeSound` | 포격형 엘리트의 곡사 포탄. 시간 기반 포물선, 착탄 원 예고, 착탄 시 원형 폭발 |

## Enemy/
| 클래스 | 주요 멤버 | 설명 |
|---|---|---|
| `UEnemyData` | `MaxHealth`, `MoveSpeed`, `AttackType`, `AttackRange`, `AttackDamage`, `AttackWindup`, `AttackCooldown`, `AttackDamageType`, `MeleeHitRadius`, `ProjectileClass`, `ProjectileSpeed`, 엘리트 `Charge*`/`Slam*`, 사망 팝 `DeathColor`/`DeathPopScale`, 포격형 `ArtilleryRange`, `Mortar*`, `Sprinkler*`, `Laser*` | 적 종류별 수치 DataAsset |
| `EEnemyAttackType` | `Melee`, `Ranged`, `Brute`, `Artillery` | 공격 방식 구분(파생 클래스 대신). Brute = 엘리트(돌진·내려찍기), Artillery = 포격형 엘리트 |
| `EEnemyAttackPattern` | `None`, `Basic`, `Charge`, `Slam`, `Mortar`, `Sprinkler`, `Laser` | 지금 쓰는 패턴 |
| `AEnemyBase` (Abstract) | `CanStartAttack()`, `TryStartAttack()`, `StartAttack()`, `UpdateAttack()`, `IsAttacking()`, `IsCharging()`, `IsSprinkling()`, `GetCurrentPattern()`, `GetChargeDirection()`, `GetLaserDirection()`, `CancelAttack()`, `IsStaggered()`, `GetStopDistance()`, `ShouldFaceTarget()`, `GetTelegraph()`, 사운드 `MortarLaunchSound`/`SprinklerSound`/`LaserFireSound`, `LaserColor` | 데이터 적용, 패턴 선택, 공격 준비(바닥 예고)→판정→쿨다운, 엘리트 돌진(슈퍼아머)·내려찍기, 포격형 곡사 포탄·스프링클러·레이저(돌아가며), 사망 시 AI 해제 |
| `AEnemyAIController` | `TickBehavior()`→`EEnemyAIState`, `GetState()` | 대기/추적/공격 상태 머신 |

## Item/
| 클래스 | 주요 멤버 | 설명 |
|---|---|---|
| `APickupBase` (Abstract) | `TryPickup()`, `UpdatePickup()`, `IsBeingPulled()`, `CanApplyTo()`/`ApplyTo()`(순수 가상), `ReceivePickedUp`(BP 이벤트), 컴포넌트 `Trigger`/`FloatRoot`/`ItemMesh`/`OutlineMesh`/`Rotator`, 수치 `Lifetime`, `MagnetRadius`, `MagnetStartSpeed`, `MagnetAcceleration`, `CollectDistance`, `BobHeight`, `BobPeriod`, `OutlineScale`, `OutlineMaterial`, `AmbientEffectClass`, `AmbientEffectInterval` | 아이템 공통: 플레이어만, 둥둥 뜨기, 먹을 수 있을 때만 자석, 검은 외곽선(inverted hull), 수명, 올라와 있는 동안 0.25초마다 재확인 |
| `AHealthPickup` (Abstract) | `GetHealAmount()`, `HealAmount` | 회복약. 살아 있고 HP가 가득이 아닐 때만 |
| `AAmmoPickup` (Abstract) | `AmmoAmount`, `BurningDuration`, `IsBurning()` | 샷건 탄약. 2발이면 못 먹음, 1발이면 +1, 재장전 중이면 즉시 완료. `BurningDuration` > 0이면 불타는 탄약(가득이어도 먹고, 그 시간 동안 재장전 없음) |

## Game/
| 클래스 | 주요 멤버 | 설명 |
|---|---|---|
| `ATopDownGameMode` | `RegisterEnemy()`, `TrySpawnEnemyAround()`, `SetSpawnTable()`, `SpawnHealthPickupAt()`, `SpawnAmmoPickupAt(Location, bBurning)`, `SpawnDeathPop()`, `AmmoPickupClass`, `AmmoDropChance`, `BurningAmmoPickupClass`, `BurningAmmoChance`, `DeathPopClass`, `RestartGame()`, `GetAliveEnemyCount()` | 스폰, 처치·게임 오버 판정, 드롭(회복약이 안 나오면 탄약), BGM |
| `FEnemySpawnEntry` | `EnemyClass`, `Weight`, `SpawnCooldown`, `MaxAlive`, `GroupSize` | 스폰 테이블 한 줄 (종류별 쿨다운, 동시 최대, 무리) |
| `ATopDownGameState` | `AddKill()`, `SetGameOver()`, `GetKillCount()`, `IsGameOver()`, `OnKillCountChanged`, `OnGameOver` | 판 상태 |
| `ATopDownPlayerController` (Abstract) | `SetGamePaused()`, `ReturnToMainMenu()`, `RestartGameLevel()`, `QuitToDesktop()` | 입력, 커서 조준, 화면 전환 |
| `AGroundDecorator` (Abstract) | `Regenerate()`, `GetGrassInstanceCount()`, `GetFlowerInstanceCount()`, `GetHedgeInstanceCount()`, `GetTreeInstanceCount()`, `IsOutsideWalls()`, `HalfExtent`, `GrassClumps`, `FlowerPatches`, `Seed`, 벽 너머: `WallExtent`, `OuterExtent`, `OuterGrassClumps`, `OuterFlowerPatches`, `TreeCount`, `TreeSpacing`, `TreeWallMargin`, 컴포넌트 `HedgeDark`/`HedgeLight`/`Trees`/`OuterGround` | 바닥 잔디·야생화 장식과 벽 너머 숲(덤불 울타리, 고목, 이어지는 바닥). InstancedStaticMesh, 고정 시드, 충돌 없음 |
| `AMainMenuPlayerController` (Abstract) | `StartGame()`, `QuitToDesktop()`, `UpdateWalk()`, `GetWalker()`, `GetMenuCamera()`, `BackgroundLevel`, `WalkerClass`, `WalkStart`, `WalkEndX`, `WalkSpeed`, `CameraDistance`, `CameraHeight`, `CameraPitch`, `CameraFOV`, `LoopFadeTime` | 메인 메뉴. 배경 맵을 불러와 캐릭터가 걷는 옆모습을 보여 준다 |

## UI/
| 클래스 | 주요 멤버 | 설명 |
|---|---|---|
| `UHUDViewModel` | `BindPlayer()`, `BindGameState()`, `UpdateCooldowns()`, FieldNotify: `CurrentHealth`, `MaxHealth`, `HealthPercent`, `KillCount`, `Dash/ShotgunCooldownRemaining/Ratio` | MVVM ViewModel |
| `UHUDWidget` | `SetViewModel()`, BindWidget: `HealthBar`, `HealthBarDelayed`, `HealthText`, `KillCountText`, `DashIcon`, `DashCooldownText`, BindWidgetOptional: `UltimateIcon`, `UltimateGalaxy`, `UltimatePulse`, `HeartbeatAt()`, `IsUltimateEffectShown()` | HUD View (샷건은 캐릭터 옆 `UShotgunAmmoWidget`으로 옮김) |
| `UShotgunAmmoWidget` | `SetPlayer()`, BindWidget: `RingImage`, `ShellImage0/1`, BindWidgetOptional: `ShellBase0/1`, `FlameImage`(불타는 탄약 불꽃), `RingBurningColor`, `IsShowingFlame()`, 색 `ShellReadyColor`/`ShellSpentColor`, `BaseReadyColor`/`BaseSpentColor`, `RingReloadColor`/`RingReadyColor` | 캐릭터 오른쪽 위 탄 표시(빨간 탄 + 노란 밑동 2개, 재장전 링) |
| `FDelayedBar` | `SetTarget()`, `Tick()`, `Snap()`, `Front`, `Delayed` | HP바 지연 감소 계산 |
| `UOverheadHealthWidget` | `SetHealthComponent()`, BindWidget: `HealthBar`, `HealthBarDelayed` | 머리 위 HP바. 적은 `WBP_OverheadHealth`, 플레이어는 검은 테두리가 있는 `WBP_OverheadHealthPlayer` |
| `UCooldownRingWidget` | `SetPlayer()`, `ChargeColor`, `ChargeFullColor`, `ComboMinOpacity`, BindWidget: `RingImage` | 발밑 링: 콤보 단계(3칸) + 차징 진행도 |
| `USlashArcWidget` | `Play(Start, Sweep, bReverse, SweepTime, Color)`, BindWidget: `ArcImage` | 근접 베기 호 (콤보 방향, 회전, 차징) |
| `UDamageNumberWidget` | `Show()`, `AddAmount()`, `ScaleAt()`, `OpacityAt()`, BindWidget: `NumberText` | 데미지 숫자 팝 |
| `ADamageNumberActor` (Abstract) | `Show()`, `AddAmount()`, `GetAmount()`, `GetColor()` | 데미지 숫자 수명 관리 |
| `UTopDownMenuWidget` / `UMainMenuWidget` / `UPauseMenuWidget` / `UGameOverWidget` | BindWidget 버튼들, `ClickSound`, `SetKillCount()` | 메뉴 |
| `ATopDownHUD` (Abstract) | `ShowPauseMenu()`, `ShowGameOver()`, `GetViewModel()` | UI 생성과 소유 |

## Tests/
| 파일 | 내용 |
|---|---|
| `TopDownTestHelpers.h` | `FScopedTestWorld`(GameInstance → SetGameMode → BeginPlay), `StepPellets()`(산탄 투사체 스윕 이동), `GetHealth()`, `Damage()` |
| `TopDownCombatTests.cpp` | 근접·산탄·대시·HP·게임 규칙·입력 매핑 |
| `TopDownEnemyTests.cpp` | 적 데이터, AI, 탄, 대기, 스폰 |
| `TopDownItemTests.cpp` | 회복 아이템, 드롭 |
| `TopDownUITests.cpp` | 지연 HP바, 데미지 숫자, ViewModel |
| `TopDownContentTests.cpp` | 엘리트 돌진·내려찍기, 러너·스폰 규칙, 콤보, 차징(직사각형 구간·내려찍기), 대시 베기, 샷건 2연발·탄 표시, 무기 모델 연출, 탄약 아이템·자석·외곽선, 포격형 엘리트, 바닥 장식 |
| `TopDownFeedbackTests.cpp` | 타격감(플래시 머티리얼 포함), 경직 취소, 산탄 투사체 비행·부채꼴 폭발, 에셋 연결 |

## 기타
- `LogTopDown` (`TopDownUEProj.h`): 게임 로그 카테고리
- `Tools/SynthAudio.ps1`: 효과음·BGM 합성 스크립트
