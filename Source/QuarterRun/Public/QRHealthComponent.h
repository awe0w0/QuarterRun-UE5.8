#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "QRTypes.h"

#include "QRHealthComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHealthChanged, float, float);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDeath, AActor*);

/** Centralized runtime health, mitigation, invulnerability, healing, and death handling. */
UCLASS(ClassGroup = (QuarterRun), BlueprintType, Blueprintable, meta = (BlueprintSpawnableComponent))
class QUARTERRUN_API UQRHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRHealthComponent();

	/** Resets current health to the supplied maximum and starts a fresh life. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Health")
	void Initialize(float InMaxHealth);

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Health")
	FQRDamageResult ApplyDamage(const FQRDamageSpec& Spec);

	/** Restores living actors only and never exceeds MaxHealth. */
	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Health")
	void Heal(float Amount);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Health")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Health")
	float GetHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Health")
	float GetHealthPercent() const;

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Health")
	void SetInvulnerable(bool bInInvulnerable) { bInvulnerable = bInInvulnerable; }

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Health")
	bool IsInvulnerable() const { return bInvulnerable; }

	UFUNCTION(BlueprintCallable, Category = "QuarterRun|Health")
	void SetBaseDamageReduction(float InDamageReduction);

	UFUNCTION(BlueprintPure, Category = "QuarterRun|Health")
	float GetBaseDamageReduction() const { return BaseDamageReduction; }

	/** Broadcasts CurrentHealth and MaxHealth, in that order. */
	FOnHealthChanged OnHealthChanged;

	/** Broadcast once per initialized life, passing this component's owning actor. */
	FOnDeath OnDeath;

private:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	float CurrentHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true", ClampMin = "0.0", ClampMax = "1.0"))
	float BaseDamageReduction = 0.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	bool bInvulnerable = false;

	bool bDeathBroadcast = false;
};
