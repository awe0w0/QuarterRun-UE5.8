#include "QRImpactCameraShake.h"

namespace QRImpactShake
{
	constexpr float Duration = 0.14f;
	constexpr float BlendIn = 0.01f;
	constexpr float BlendOut = 0.07f;
}

UQRImpactCameraShakePattern::UQRImpactCameraShakePattern(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UQRImpactCameraShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	OutInfo.Duration = QRImpactShake::Duration;
	OutInfo.BlendIn = QRImpactShake::BlendIn;
	OutInfo.BlendOut = QRImpactShake::BlendOut;
}

void UQRImpactCameraShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	State.Start(this, Params);
	if (!Params.bIsRestarting)
	{
		PhaseOffset = FMath::FRandRange(0.0f, 2.0f * PI);
	}
}

void UQRImpactCameraShakePattern::UpdateShakePatternImpl(
	const FCameraShakePatternUpdateParams& Params,
	FCameraShakePatternUpdateResult& OutResult)
{
	EvaluateShake(State.GetElapsedTime() + Params.DeltaTime, OutResult);
	OutResult.ApplyScale(State.Update(Params.DeltaTime));
}

void UQRImpactCameraShakePattern::ScrubShakePatternImpl(
	const FCameraShakePatternScrubParams& Params,
	FCameraShakePatternUpdateResult& OutResult)
{
	EvaluateShake(Params.AbsoluteTime, OutResult);
	OutResult.ApplyScale(State.Scrub(Params.AbsoluteTime));
}

bool UQRImpactCameraShakePattern::IsFinishedImpl() const
{
	return !State.IsPlaying();
}

void UQRImpactCameraShakePattern::StopShakePatternImpl(const FCameraShakePatternStopParams& Params)
{
	State.Stop(Params.bImmediately);
}

void UQRImpactCameraShakePattern::TeardownShakePatternImpl()
{
	State = FCameraShakeState();
}

void UQRImpactCameraShakePattern::EvaluateShake(
	const float TimeSeconds,
	FCameraShakePatternUpdateResult& OutResult) const
{
	const float FastWave = FMath::Sin(TimeSeconds * 92.0f + PhaseOffset);
	const float CrossWave = FMath::Sin(TimeSeconds * 67.0f + PhaseOffset * 0.73f);
	OutResult.Location = FVector(0.0f, FastWave * 8.0f, CrossWave * 5.0f);
	OutResult.Rotation = FRotator(CrossWave * 0.45f, FastWave * 0.65f, CrossWave * 0.20f);
}

UQRImpactCameraShake::UQRImpactCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UQRImpactCameraShakePattern>(TEXT("RootShakePattern")))
{
	bSingleInstance = true;
}
