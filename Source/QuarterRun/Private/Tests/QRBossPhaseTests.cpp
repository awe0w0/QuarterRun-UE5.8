#include "QRBossSentinel.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQRBossPhaseAutomationTest,
	"QuarterRun.Core.BossPhase",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FQRBossPhaseAutomationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;

	auto PhaseNumber = [](const EQRBossPhase Phase)
	{
		return static_cast<int32>(Phase);
	};

	TestEqual(
		TEXT("Full health resolves to Phase 1"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(1.0f, EQRBossPhase::Phase1)),
		PhaseNumber(EQRBossPhase::Phase1));
	TestEqual(
		TEXT("The 70 percent boundary remains Phase 1"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(0.70f, EQRBossPhase::Phase1)),
		PhaseNumber(EQRBossPhase::Phase1));
	TestEqual(
		TEXT("Below 70 percent resolves to Phase 2"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(0.699f, EQRBossPhase::Phase1)),
		PhaseNumber(EQRBossPhase::Phase2));
	TestEqual(
		TEXT("The 35 percent boundary remains Phase 2"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(0.35f, EQRBossPhase::Phase2)),
		PhaseNumber(EQRBossPhase::Phase2));
	TestEqual(
		TEXT("Below 35 percent resolves to Phase 3"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(0.349f, EQRBossPhase::Phase2)),
		PhaseNumber(EQRBossPhase::Phase3));
	TestEqual(
		TEXT("Zero health resolves to Dead"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(0.0f, EQRBossPhase::Phase3)),
		PhaseNumber(EQRBossPhase::Dead));

	TestEqual(
		TEXT("A later phase cannot regress when health ratio rises"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(0.95f, EQRBossPhase::Phase3)),
		PhaseNumber(EQRBossPhase::Phase3));
	TestEqual(
		TEXT("Dead is terminal"),
		PhaseNumber(AQRBossSentinel::ResolvePhaseForHealthRatio(1.0f, EQRBossPhase::Dead)),
		PhaseNumber(EQRBossPhase::Dead));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
