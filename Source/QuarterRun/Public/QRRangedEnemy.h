#pragma once

#include "CoreMinimal.h"
#include "QREnemyBase.h"

#include "QRRangedEnemy.generated.h"

class AQRProjectile;

/** Spitter: maintains a readable distance band, strafes, telegraphs and fires enemy projectiles. */
UCLASS()
class QUARTERRUN_API AQRRangedEnemy : public AQREnemyBase
{
	GENERATED_BODY()

public:
	AQRRangedEnemy();

	virtual void Tick(float DeltaSeconds) override;
	virtual void InterruptAttackWindup() override;

protected:
	virtual void OnSpawnFinished() override;

private:
	void StartShotTelegraph();
	void FireProjectile();
	void BeginRecovery();
	void FinishRecovery();

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged")
	TSubclassOf<AQRProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "1.0"))
	float RetreatDistance = 650.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "1.0"))
	float IdealDistance = 850.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "1.0"))
	float ApproachDistance = 1050.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "1.0"))
	float MaximumFireDistance = 1450.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "0.0"))
	float ProjectileDamage = 8.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "0.0"))
	float TelegraphDuration = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "1.0"))
	float ProjectileSpeed = 950.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Ranged", meta = (ClampMin = "0.0"))
	float RecoveryDuration = 0.20f;

	FVector TelegraphDirection = FVector::ForwardVector;
	float NextShotAllowedTime = 0.0f;
	float StrafeSign = 1.0f;
};
