#include "QRHealthComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQRHealthComponentAutomationTest,
	"QuarterRun.Core.Health",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FQRHealthComponentAutomationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UQRHealthComponent* Health = NewObject<UQRHealthComponent>(GetTransientPackage());
	TestNotNull(TEXT("A transient health component can be created"), Health);
	if (!Health)
	{
		return false;
	}

	int32 DeathCount = 0;
	Health->OnDeath.AddLambda([&DeathCount](AActor*)
	{
		++DeathCount;
	});

	Health->Initialize(100.0f);
	TestEqual(TEXT("Initialize sets maximum health"), Health->GetMaxHealth(), 100.0f);
	TestEqual(TEXT("Initialize fills current health"), Health->GetHealth(), 100.0f);
	TestFalse(TEXT("Initialized health is alive"), Health->IsDead());
	TestEqual(TEXT("Health percent starts full"), Health->GetHealthPercent(), 1.0f);

	FQRDamageSpec Damage;
	Damage.Damage = 35.0f;
	const FQRDamageResult FirstHit = Health->ApplyDamage(Damage);
	TestEqual(TEXT("Damage is applied"), FirstHit.AppliedDamage, 35.0f);
	TestEqual(TEXT("Damage lowers current health"), Health->GetHealth(), 65.0f);

	Health->Heal(20.0f);
	TestEqual(TEXT("Healing restores health"), Health->GetHealth(), 85.0f);
	Health->Heal(1000.0f);
	TestEqual(TEXT("Healing cannot exceed maximum health"), Health->GetHealth(), 100.0f);

	Damage.Damage = 150.0f;
	const FQRDamageResult LethalHit = Health->ApplyDamage(Damage);
	TestTrue(TEXT("Lethal damage reports a kill"), LethalHit.bKilled);
	TestEqual(TEXT("Overkill only applies remaining health"), LethalHit.AppliedDamage, 100.0f);
	TestTrue(TEXT("Lethal damage makes the component dead"), Health->IsDead());
	TestEqual(TEXT("Death broadcasts once"), DeathCount, 1);

	const FQRDamageResult PostDeathHit = Health->ApplyDamage(Damage);
	TestTrue(TEXT("Damage after death is blocked"), PostDeathHit.bBlocked);
	TestEqual(TEXT("Repeated lethal damage does not rebroadcast death"), DeathCount, 1);
	Health->Heal(100.0f);
	TestEqual(TEXT("Healing does not implicitly revive a dead actor"), Health->GetHealth(), 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQRDamageAutomationTest,
	"QuarterRun.Core.Damage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FQRDamageAutomationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	UQRHealthComponent* Health = NewObject<UQRHealthComponent>(GetTransientPackage());
	TestNotNull(TEXT("A transient health component can be created"), Health);
	if (!Health)
	{
		return false;
	}

	Health->Initialize(200.0f);

	FQRDamageSpec NormalDamage;
	NormalDamage.Damage = 20.0f;
	const FQRDamageResult NormalResult = Health->ApplyDamage(NormalDamage);
	TestEqual(TEXT("Normal damage uses its base amount"), NormalResult.AppliedDamage, 20.0f);
	TestFalse(TEXT("Normal damage is not critical"), NormalResult.bCritical);
	TestFalse(TEXT("Normal damage is not blocked"), NormalResult.bBlocked);

	FQRDamageSpec ReducedDamage;
	ReducedDamage.Damage = 20.0f;
	ReducedDamage.DamageReduction = 0.25f;
	const FQRDamageResult ReducedResult = Health->ApplyDamage(ReducedDamage);
	TestEqual(TEXT("Per-hit reduction mitigates damage"), ReducedResult.AppliedDamage, 15.0f);

	FQRDamageSpec CriticalDamage;
	CriticalDamage.Damage = 10.0f;
	CriticalDamage.CritChance = 1.0f;
	CriticalDamage.CritMultiplier = 2.0f;
	const FQRDamageResult CriticalResult = Health->ApplyDamage(CriticalDamage);
	TestTrue(TEXT("One hundred percent critical chance always crits"), CriticalResult.bCritical);
	TestEqual(TEXT("Critical damage uses the critical multiplier"), CriticalResult.AppliedDamage, 20.0f);

	const float HealthBeforeInvulnerability = Health->GetHealth();
	FQRDamageSpec InvulnerableDamage;
	InvulnerableDamage.Damage = 100.0f;
	InvulnerableDamage.bInvulnerable = true;
	const FQRDamageResult InvulnerableResult = Health->ApplyDamage(InvulnerableDamage);
	TestTrue(TEXT("Invulnerable damage attempts are blocked"), InvulnerableResult.bBlocked);
	TestEqual(TEXT("Invulnerability preserves health"), Health->GetHealth(), HealthBeforeInvulnerability);

	Health->SetInvulnerable(true);
	const FQRDamageResult ComponentInvulnerableResult = Health->ApplyDamage(NormalDamage);
	TestTrue(TEXT("Component invulnerability blocks damage"), ComponentInvulnerableResult.bBlocked);
	Health->SetInvulnerable(false);

	Health->SetBaseDamageReduction(0.5f);
	FQRDamageSpec StackedReductionDamage;
	StackedReductionDamage.Damage = 40.0f;
	StackedReductionDamage.DamageReduction = 0.5f;
	const FQRDamageResult StackedReductionResult = Health->ApplyDamage(StackedReductionDamage);
	TestEqual(TEXT("Reductions stack multiplicatively"), StackedReductionResult.AppliedDamage, 10.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
