#include "Combat/TopDownCameraShake.h"

#include "Shakes/PerlinNoiseCameraShakePattern.h"

UTopDownHitShake::UTopDownHitShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 같은 쉐이크가 겹쳐 쌓이지 않게 한다. 연속으로 맞아도 화면이 점점 크게 흔들리지 않는다.
	bSingleInstance = true;

	UPerlinNoiseCameraShakePattern* Pattern = ObjectInitializer.CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(this, TEXT("RootShakePattern"));
	Pattern->Duration = ShakeDuration;
	Pattern->BlendInTime = 0.f;           // 맞는 순간 바로 흔들린다
	Pattern->BlendOutTime = 0.1f;

	// 위치: 아주 작게 (cm). 탑다운이라 화면 평면(Y, Z)만 흔든다.
	Pattern->X.Amplitude = 0.f;
	Pattern->Y.Amplitude = 3.f;   Pattern->Y.Frequency = 30.f;
	Pattern->Z.Amplitude = 3.f;   Pattern->Z.Frequency = 30.f;

	// 회전: 아주 작게 (도)
	Pattern->Pitch.Amplitude = 0.4f; Pattern->Pitch.Frequency = 25.f;
	Pattern->Yaw.Amplitude = 0.4f;   Pattern->Yaw.Frequency = 25.f;
	Pattern->Roll.Amplitude = 0.f;
	Pattern->FOV.Amplitude = 0.f;

	SetRootShakePattern(Pattern);
}
