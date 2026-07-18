#pragma once

#include "CoreMinimal.h"
#include "QREnemyBase.h"

#include "QRMeleeEnemy.generated.h"

/** Crawler: seek, readable windup, short lunge, recovery. */
UCLASS()
class QUARTERRUN_API AQRMeleeEnemy : public AQREnemyBase
{
	GENERATED_BODY()

public:
	AQRMeleeEnemy();

	virtual void Tick(float DeltaSeconds) override;
	virtual void InterruptAttackWindup() override;

protected:
	virtual void OnSpawnFinished() override;

private:
	void StartAttackTelegraph();
	void StartLunge();
	void BeginRecovery();
	void FinishRecovery();

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Melee", meta = (ClampMin = "1.0"))
	float AttackDistance = 120.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Melee", meta = (ClampMin = "0.0"))
	float ContactDamage = 12.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Melee", meta = (ClampMin = "0.0"))
	float TelegraphDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Melee", meta = (ClampMin = "0.0"))
	float LungeDuration = 0.18f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Melee", meta = (ClampMin = "0.0"))
	float LungeSpeed = 760.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Melee", meta = (ClampMin = "0.0"))
	float RecoveryDuration = 0.35f;

	FVector LungeDirection = FVector::ForwardVector;
	float NextAttackAllowedTime = 0.0f;
	bool bDamageAppliedThisLunge = false;
};
