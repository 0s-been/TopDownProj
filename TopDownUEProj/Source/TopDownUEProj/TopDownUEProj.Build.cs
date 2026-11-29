// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class TopDownUEProj : ModuleRules
{
	public TopDownUEProj(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Unity 빌드(여러 cpp를 하나로 묶어 컴파일)를 끈다. 파일마다 익명 네임스페이스에 같은 이름의 상수
		// (ProgressParam, DirParam 등)와 테스트 도우미를 두는데, 바뀐 파일이 많으면 묶음 구성이 달라져 서로 충돌했다.
		// 파일 하나씩 컴파일하면 이런 충돌이 생기지 않고, 고친 파일만 다시 컴파일하므로 반복 빌드도 가볍다.
		bUseUnity = false;

		// 기능별 폴더(Character/, Combat/ 등)의 헤더를 모듈 루트 기준 경로로 include하기 위해 추가
		// 예: #include "Combat/HealthComponent.h"
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		// AIModule: 적 AI 컨트롤러(AAIController, SetFocus)
		// UMG, Slate, SlateCore: 위젯 기반 클래스와 WidgetComponent
		// ModelViewViewModel, FieldNotification: HUD ViewModel (MVVM)
		// EngineCameras: 카메라 쉐이크 Perlin 패턴
		PrivateDependencyModuleNames.AddRange(new string[] { "AIModule", "UMG", "Slate", "SlateCore", "ModelViewViewModel", "FieldNotification", "EngineCameras" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
