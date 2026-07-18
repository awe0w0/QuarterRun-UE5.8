#include "QRHealthComponent.h"

#include "GameFramework/Actor.h"

UQRHealthComponent::UQRHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UQRHealthComponent::Initialize(const float InMaxHealth)
{
	MaxHealth = FMath::Max(0.0f, InMaxHealth);
	CurrentHealth = MaxHealth;
	bInvulnerable = false;
	bDeathBroadcast = false;
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
}

FQRDamageResult UQRHealthComponent::ApplyDamage(const FQRDamageSpec& Spec)
{
	FQRDamageResult Result;
	Result.HealthBefore = CurrentHealth;
	Result.HealthAfter = CurrentHealth;

	if (IsDead() || bInvulnerable || Spec.bInvulnerable)
	{
		Result.bBlocked = true;
		return Result;
	}

	const float RawDamage = FMath::Max(0.0f, Spec.Damage);
	if (RawDamage <= UE_SMALL_NUMBER)
	{
		Result.bBlocked = true;
		return Result;
	}

	const float ClampedCritChance = FMath::Clamp(Spec.CritChance, 0.0f, 1.0f);
	Result.bCritical = Spec.bCanCrit && ClampedCritChance > 0.0f
		&& (ClampedCritChance >= 1.0f || FMath::FRand() < ClampedCritChance);

	const float CriticalMultiplier = Result.bCritical
		? FMath::Max(1.0f, Spec.CritMultiplier)
		: 1.0f;
	const float PerHitReduction = FMath::Clamp(Spec.DamageReduction, 0.0f, 1.0f);
	const float TargetReduction = FMath::Clamp(BaseDamageReduction, 0.0f, 1.0f);
	const float CombinedReduction = 1.0f - ((1.0f - PerHitReduction) * (1.0f - TargetReduction));
	const float EffectiveDamage = RawDamage * CriticalMultiplier * (1.0f - CombinedReduction);

	if (EffectiveDamage <= UE_SMALL_NUMBER)
	{
		Result.bBlocked = true;
		return Result;
	}

	Result.AppliedDamage = FMath::Min(CurrentHealth, EffectiveDamage);
	CurrentHealth = FMath::Clamp(CurrentHealth - Result.AppliedDamage, 0.0f, MaxHealth);
	Result.HealthAfter = CurrentHealth;
	Result.bKilled = IsDead();

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (Result.bKilled && !bDeathBroadcast)
	{
		bDeathBroadcast = true;
		OnDeath.Broadcast(GetOwner());
	}

	return Result;
}

void UQRHealthComponent::Heal(const float Amount)
{
	if (IsDead() || Amount <= 0.0f || CurrentHealth >= MaxHealth)
	{
		return;
	}

	const float PreviousHealth = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth + Amount, 0.0f, MaxHealth);
	if (!FMath::IsNearlyEqual(PreviousHealth, CurrentHealth))
	{
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	}
}

bool UQRHealthComponent::IsDead() const
{
	return CurrentHealth <= 0.0f;
}

float UQRHealthComponent::GetHealthPercent() const
{
	return MaxHealth > UE_SMALL_NUMBER ? CurrentHealth / MaxHealth : 0.0f;
}

void UQRHealthComponent::SetBaseDamageReduction(const float InDamageReduction)
{
	BaseDamageReduction = FMath::Clamp(InDamageReduction, 0.0f, 1.0f);
}
