#pragma once

#include "CoreMinimal.h"

#include "QRTypes.generated.h"

class AActor;
class AController;

UENUM(BlueprintType)
enum class EQRTeam : uint8
{
	Neutral UMETA(DisplayName = "Neutral"),
	Player UMETA(DisplayName = "Player"),
	Enemy UMETA(DisplayName = "Enemy")
};

UENUM(BlueprintType)
enum class EQRUpgradeId : uint8
{
	UPG_DAMAGE UMETA(DisplayName = "Overloaded Warhead"),
	UPG_FIRE_RATE UMETA(DisplayName = "Rapid Charge"),
	UPG_PIERCE UMETA(DisplayName = "Piercing Coil"),
	UPG_SPLIT UMETA(DisplayName = "Split Pulse"),
	UPG_CRIT UMETA(DisplayName = "Unstable Crystal Core"),
	UPG_DASH_CD UMETA(DisplayName = "Phase Cooling"),
	UPG_DASH_BLAST UMETA(DisplayName = "Phase Trail"),
	UPG_PULSE_CD UMETA(DisplayName = "Resonance Circuit"),
	UPG_MAX_HP UMETA(DisplayName = "Reinforced Shell"),
	UPG_MAGNET UMETA(DisplayName = "Magnetic Recovery"),
	UPG_PROJECTILE_SIZE UMETA(DisplayName = "Beam Expander"),
	UPG_MOVE_SPEED UMETA(DisplayName = "Vector Thruster")
};

UENUM(BlueprintType)
enum class EQRRunState : uint8
{
	Intro UMETA(DisplayName = "Intro"),
	TutorialWave UMETA(DisplayName = "Tutorial Wave"),
	MixedWave UMETA(DisplayName = "Mixed Wave"),
	EliteWave UMETA(DisplayName = "Elite Wave"),
	BossIntro UMETA(DisplayName = "Boss Intro"),
	BossFight UMETA(DisplayName = "Boss Fight"),
	Victory UMETA(DisplayName = "Victory"),
	Defeat UMETA(DisplayName = "Defeat")
};

/** A complete, caller-supplied description of one damage attempt. */
USTRUCT(BlueprintType)
struct QUARTERRUN_API FQRDamageSpec
{
	GENERATED_BODY()

	/** Damage before critical multiplication and mitigation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0.0"))
	float Damage = 0.0f;

	/** Per-hit mitigation in the [0, 1] range. It stacks multiplicatively with the target's base mitigation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DamageReduction = 0.0f;

	/** Critical probability in the [0, 1] range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Critical", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CritChance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Critical", meta = (ClampMin = "1.0"))
	float CritMultiplier = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage|Critical")
	bool bCanCrit = true;

	/** Allows transient states such as a dash or boss phase transition to reject this attempt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	bool bInvulnerable = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EQRTeam SourceTeam = EQRTeam::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TObjectPtr<AActor> SourceActor = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	TObjectPtr<AController> InstigatorController = nullptr;
};

/** Observable outcome of a damage attempt, including overkill-safe applied damage. */
USTRUCT(BlueprintType)
struct QUARTERRUN_API FQRDamageResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	float AppliedDamage = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	float HealthBefore = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	float HealthAfter = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	bool bCritical = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	bool bKilled = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Damage")
	bool bBlocked = false;
};

USTRUCT(BlueprintType)
struct QUARTERRUN_API FQRSpawnBatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0"))
	int32 MeleeCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0"))
	int32 RangedCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0"))
	int32 EliteCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0.0"))
	float DelayBefore = 0.0f;
};

USTRUCT(BlueprintType)
struct QUARTERRUN_API FQRWavePlan
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	FName WaveId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	TArray<FQRSpawnBatch> Batches;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	bool bGrantUpgradeAfter = false;
};
