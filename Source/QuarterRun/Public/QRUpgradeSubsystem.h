#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QRTypes.h"
#include "QRUpgradeSubsystem.generated.h"

class AQRPlayerPawn;

USTRUCT(BlueprintType)
struct QUARTERRUN_API FQRUpgradeDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EQRUpgradeId Id = EQRUpgradeId::UPG_DAMAGE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxLevel = 1;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnQRUpgradeApplied, EQRUpgradeId, int32);

UCLASS()
class QUARTERRUN_API UQRUpgradeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Upgrade")
	const TArray<FQRUpgradeDefinition>& GetDefinitions() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Upgrade")
	const FQRUpgradeDefinition& GetDefinition(EQRUpgradeId Id) const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Upgrade")
	int32 GetLevel(EQRUpgradeId Id) const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Upgrade")
	bool IsMaxed(EQRUpgradeId Id) const;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Upgrade")
	TArray<EQRUpgradeId> DrawChoices(int32 Count = 3);

	TArray<EQRUpgradeId> DrawChoicesWithSeed(int32 Count, int32 Seed) const;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Upgrade")
	bool ApplyUpgrade(EQRUpgradeId Id, AQRPlayerPawn* Player);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Upgrade")
	void ResetRun();

	/** Used by deterministic tests and smoke setup; clamps to the definition maximum. */
	void SetLevel(EQRUpgradeId Id, int32 NewLevel);

	float GetDamageMultiplier() const;
	float GetFireIntervalMultiplier() const;
	float GetDashCooldownMultiplier() const;
	float GetPulseCooldownMultiplier() const;

	FOnQRUpgradeApplied OnUpgradeApplied;

private:
	void RegisterDefinitions();
	void EnsureDefinitions() const;

	UPROPERTY()
	TArray<FQRUpgradeDefinition> Definitions;

	UPROPERTY()
	TMap<EQRUpgradeId, int32> Levels;

	mutable FRandomStream RuntimeRandom;
};
