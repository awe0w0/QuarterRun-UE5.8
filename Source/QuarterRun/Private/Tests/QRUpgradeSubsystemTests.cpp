#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "QRUpgradeSubsystem.h"
#include "Engine/GameInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQRUpgradePoolTest, "QuarterRun.Core.UpgradePool",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQRUpgradePoolTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQRUpgradeSubsystem* Subsystem = NewObject<UQRUpgradeSubsystem>(GameInstance);
	TestNotNull(TEXT("Game instance test outer can be constructed"), GameInstance);
	TestNotNull(TEXT("Upgrade subsystem can be constructed"), Subsystem);
	TestEqual(TEXT("All twelve upgrade definitions exist"), Subsystem->GetDefinitions().Num(), 12);

	const TArray<EQRUpgradeId> First = Subsystem->DrawChoicesWithSeed(3, 1337);
	const TArray<EQRUpgradeId> Second = Subsystem->DrawChoicesWithSeed(3, 1337);
	TestEqual(TEXT("Exactly three choices are returned"), First.Num(), 3);
	TestTrue(TEXT("Fixed seed is deterministic"), First == Second);
	TSet<EQRUpgradeId> Unique;
	for (const EQRUpgradeId Choice : First) Unique.Add(Choice);
	TestEqual(TEXT("Choices are unique"), Unique.Num(), 3);

	Subsystem->SetLevel(EQRUpgradeId::UPG_DAMAGE, 3);
	const TArray<EQRUpgradeId> WithoutMaxed = Subsystem->DrawChoicesWithSeed(12, 1337);
	TestFalse(TEXT("Max-level upgrade is excluded"), WithoutMaxed.Contains(EQRUpgradeId::UPG_DAMAGE));

	Subsystem->SetLevel(EQRUpgradeId::UPG_DAMAGE, 1);
	TestTrue(TEXT("Damage formula is +20 percent per level"), FMath::IsNearlyEqual(Subsystem->GetDamageMultiplier(), 1.2f));
	Subsystem->SetLevel(EQRUpgradeId::UPG_FIRE_RATE, 1);
	TestTrue(TEXT("Fire interval formula is -12 percent per level"), FMath::IsNearlyEqual(Subsystem->GetFireIntervalMultiplier(), 0.88f));
	return true;
}

#endif
