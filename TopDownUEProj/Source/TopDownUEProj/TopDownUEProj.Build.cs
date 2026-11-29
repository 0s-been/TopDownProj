// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class TopDownUEProj : ModuleRules
{
	public TopDownUEProj(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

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
