// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

// 게임 전용 로그 카테고리. 출력 로그에서 "LogTopDown"으로 우리 로그만 걸러 볼 수 있다.
// 상세 로그는 콘솔에서 "Log LogTopDown Verbose"로 켠다.
TOPDOWNUEPROJ_API DECLARE_LOG_CATEGORY_EXTERN(LogTopDown, Log, All);

