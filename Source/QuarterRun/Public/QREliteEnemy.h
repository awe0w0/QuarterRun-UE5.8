#pragma once

#include "CoreMinimal.h"
#include "QREnemyBase.h"

#include "QREliteEnemy.generated.h"

/** Bulwark: frontal mitigation, exposed rear core and an interruptible telegraphed charge. */
UCLASS()
class QUARTERRUN_API AQREliteEnemy : public AQREnemyBase
{
	GENERATED_BODY()

public:
	AQREliteEnemy();

	virtual void Tick(float DeltaSeconds) override;
	virtual FQRDamageResult ReceiveDirectionalDamage(
		float Damage,
		FVector SourceLocation,
		AActor* SourceActor,
		EQRTeam SourceTeam = EQRTeam::Player) override;
	virtual void InterruptAttackWindup() override;

protected:
	virtual void OnSpawnFinished() override;
	virtual void HandleHealthChanged(float CurrentHealth, float InMaxHealth) override;

private:
	void StartChargeTelegraph();
	void StartCharge();
	void BeginRecovery();
	void FinishRecovery();
	void UpdateDirectionalMitigationFallback();
	bool IsSourceInFront(const FVector& SourceLocation) const;
	bool IsSourceBehind(const FVector& SourceLocation) const;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "0.0"))
	float ChargeDamage = 22.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "0.0"))
	float ChargeTelegraphDuration = 0.90f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "1.0"))
	float ChargeSpeed = 1200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "0.0"))
	float ChargeDuration = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "1.0"))
	float ChargeStartDistance = 1050.0f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FrontalDamageReduction = 0.65f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "1.0"))
	float RearDamageMultiplier = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "QuarterRun|Enemy|Elite", meta = (ClampMin = "0.0"))
	float RecoveryDuration = 0.60f;

	FVector ChargeDirection = FVector::ForwardVector;
	float NextChargeAllowedTime = 0.0f;
	bool bDamageAppliedThisCharge = false;
	bool bApplyingRearBonus = false;
	bool bUsingExactDirectionalDamage = false;
};
