#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "QRWaveDirector.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FQRWavePlanTest,
	"QuarterRun.Core.WavePlan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQRWavePlanTest::RunTest(const FString& Parameters)
{
	const TArray<FQRWavePlan> Plans = AQRWaveDirector::BuildDefaultWavePlans();
	TestEqual(TEXT("The run has exactly four ordered segments"), Plans.Num(), 4);
	if (Plans.Num() != 4)
	{
		return false;
	}

	TestEqual(TEXT("Segment 1 is Tutorial"), Plans[0].WaveId, FName(TEXT("Tutorial")));
	TestEqual(TEXT("Segment 2 is Mixed"), Plans[1].WaveId, FName(TEXT("Mixed")));
	TestEqual(TEXT("Segment 3 is Elite"), Plans[2].WaveId, FName(TEXT("Elite")));
	TestEqual(TEXT("Segment 4 is Boss"), Plans[3].WaveId, FName(TEXT("Boss")));

	bool bHasMelee = false;
	bool bHasRanged = false;
	bool bHasElite = false;
	bool bHasBoss = false;
	int32 UpgradeNodeCount = 0;
	for (const FQRWavePlan& Plan : Plans)
	{
		bHasBoss |= Plan.WaveId == TEXT("Boss");
		UpgradeNodeCount += Plan.bGrantUpgradeAfter ? 1 : 0;
		for (const FQRSpawnBatch& Batch : Plan.Batches)
		{
			TestTrue(TEXT("Melee count is non-negative"), Batch.MeleeCount >= 0);
			TestTrue(TEXT("Ranged count is non-negative"), Batch.RangedCount >= 0);
			TestTrue(TEXT("Elite count is non-negative"), Batch.EliteCount >= 0);
			TestTrue(TEXT("Batch delay is non-negative"), Batch.DelayBefore >= 0.0f);
			bHasMelee |= Batch.MeleeCount > 0;
			bHasRanged |= Batch.RangedCount > 0;
			bHasElite |= Batch.EliteCount > 0;
		}
	}

	TestTrue(TEXT("Plan includes melee enemies"), bHasMelee);
	TestTrue(TEXT("Plan includes ranged enemies"), bHasRanged);
	TestTrue(TEXT("Plan includes elite enemies"), bHasElite);
	TestTrue(TEXT("Plan includes a boss segment"), bHasBoss);
	TestTrue(TEXT("Plan exposes at least two upgrade nodes"), UpgradeNodeCount >= 2);
	TestTrue(TEXT("Living cap supports the authored 28-enemy pressure limit"),
		AQRWaveDirector::GetDefaultMaxAliveEnemies() >= 28);
	TestTrue(TEXT("Living cap respects the 32-enemy performance ceiling"),
		AQRWaveDirector::GetDefaultMaxAliveEnemies() <= 32);

	TestEqual(TEXT("Tutorial contains exactly 8 crawlers"),
		Plans[0].Batches[0].MeleeCount + Plans[0].Batches[1].MeleeCount,
		8);
	TestEqual(TEXT("Mixed 2B delay is 8 seconds"), Plans[1].Batches[1].DelayBefore, 8.0f);
	TestEqual(TEXT("Pressure finale contains 2 Bulwarks"), Plans[2].Batches[2].EliteCount, 2);
	return true;
}

#endif
