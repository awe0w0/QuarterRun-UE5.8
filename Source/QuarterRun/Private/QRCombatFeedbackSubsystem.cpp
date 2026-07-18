#include "QRCombatFeedbackSubsystem.h"

#include "QRAudioSubsystem.h"
#include "QRDamageNumberActor.h"
#include "QRImpactCameraShake.h"
#include "QRMeshBurstActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void UQRCombatFeedbackSubsystem::ReportHit(const FVector& Location, const FQRDamageResult& Result, const EQRTeam SourceTeam)
{
	if (Result.bBlocked || Result.AppliedDamage <= 0.0f || !GetWorld()) return;
	if (AQRDamageNumberActor* Number = GetWorld()->SpawnActor<AQRDamageNumberActor>(Location + FVector(0.0f, 0.0f, 95.0f), FRotator::ZeroRotator))
	{
		Number->InitializeNumber(Result.AppliedDamage, Result.bCritical);
	}
	SpawnBurst(Location, SourceTeam, Result.bKilled ? 10 : 6);
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UQRAudioSubsystem* Audio = GI->GetSubsystem<UQRAudioSubsystem>())
		{
			Audio->PlaySFXAtLocation(Result.bCritical ? TEXT("Crit") : TEXT("Hit"), Location, Result.bCritical ? 1.0f : 0.75f);
		}
	}
	RequestCameraShake(Result.bCritical ? 1.0f : (Result.bKilled ? 0.8f : 0.55f));
	if (Result.bCritical) RequestHitStop(0.06f, 0.45f);
}

void UQRCombatFeedbackSubsystem::SpawnBurst(const FVector& Location, const EQRTeam SourceTeam, const int32 Pieces)
{
	if (!GetWorld()) return;
	if (AQRMeshBurstActor* Burst = GetWorld()->SpawnActor<AQRMeshBurstActor>(Location, FRotator::ZeroRotator))
	{
		Burst->InitializeBurst(SourceTeam, Pieces, Pieces >= 10 ? 0.6f : 0.45f);
	}
}

void UQRCombatFeedbackSubsystem::RequestCameraShake(const float Scale)
{
	if (!GetWorld()) return;
	if (APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0))
	{
		CameraManager->StartCameraShake(
			UQRImpactCameraShake::StaticClass(),
			FMath::Clamp(Scale, 0.0f, 2.0f),
			ECameraShakePlaySpace::CameraLocal);
	}
}

void UQRCombatFeedbackSubsystem::RequestHitStop(const float RealSeconds, const float Dilation)
{
	if (bHitStopActive || !GetWorld()) return;
	bHitStopActive = true;
	const float SafeDilation = FMath::Clamp(Dilation, 0.1f, 1.0f);
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), SafeDilation);
	// TimerManager advances in dilated game time, so compensate to preserve the
	// requested short real-time pause.
	GetWorld()->GetTimerManager().SetTimer(HitStopTimer, this, &UQRCombatFeedbackSubsystem::RestoreTimeDilation,
		FMath::Max(0.01f, RealSeconds * SafeDilation), false);
}

void UQRCombatFeedbackSubsystem::RestoreTimeDilation()
{
	if (GetWorld()) UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	bHitStopActive = false;
}
