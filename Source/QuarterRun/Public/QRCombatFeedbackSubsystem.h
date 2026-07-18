#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRTypes.h"
#include "QRCombatFeedbackSubsystem.generated.h"

UCLASS()
class QUARTERRUN_API UQRCombatFeedbackSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void ReportHit(const FVector& Location, const FQRDamageResult& Result, EQRTeam SourceTeam);
	void SpawnBurst(const FVector& Location, EQRTeam SourceTeam, int32 Pieces = 8);
	void RequestCameraShake(float Scale = 0.55f);
	void RequestHitStop(float RealSeconds = 0.08f, float Dilation = 0.35f);

private:
	void RestoreTimeDilation();
	FTimerHandle HitStopTimer;
	bool bHitStopActive = false;
};
