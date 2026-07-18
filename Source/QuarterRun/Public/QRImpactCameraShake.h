#pragma once

#include "Camera/CameraShakeBase.h"
#include "QRImpactCameraShake.generated.h"

/**
 * A short, deliberately restrained combat shake.  The small camera-local
 * offsets keep arena telegraphs readable while still making every hit feel
 * physical.
 */
UCLASS()
class QUARTERRUN_API UQRImpactCameraShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

public:
	UQRImpactCameraShakePattern(const FObjectInitializer& ObjectInitializer);

private:
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(
		const FCameraShakePatternUpdateParams& Params,
		FCameraShakePatternUpdateResult& OutResult) override;
	virtual void ScrubShakePatternImpl(
		const FCameraShakePatternScrubParams& Params,
		FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;
	virtual void StopShakePatternImpl(const FCameraShakePatternStopParams& Params) override;
	virtual void TeardownShakePatternImpl() override;

	void EvaluateShake(float TimeSeconds, FCameraShakePatternUpdateResult& OutResult) const;

	FCameraShakeState State;
	float PhaseOffset = 0.0f;
};

UCLASS()
class QUARTERRUN_API UQRImpactCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UQRImpactCameraShake(const FObjectInitializer& ObjectInitializer);
};
