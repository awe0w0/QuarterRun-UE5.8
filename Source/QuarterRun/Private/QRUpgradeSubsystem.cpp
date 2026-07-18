#include "QRUpgradeSubsystem.h"

#include "QRGameInstance.h"
#include "QRPlayerPawn.h"

namespace
{
	FQRUpgradeDefinition Upgrade(const EQRUpgradeId Id, const TCHAR* Name, const TCHAR* Description, const int32 MaxLevel)
	{
		FQRUpgradeDefinition Result;
		Result.Id = Id;
		Result.Name = FText::FromString(Name);
		Result.Description = FText::FromString(Description);
		Result.MaxLevel = MaxLevel;
		return Result;
	}
}

void UQRUpgradeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RegisterDefinitions();
	RuntimeRandom.Initialize(static_cast<int32>(FPlatformTime::Cycles()));
	if (const UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()); GI && GI->IsSmokeTest())
	{
		RuntimeRandom.Initialize(GI->GetSmokeSeed());
	}
}

void UQRUpgradeSubsystem::RegisterDefinitions()
{
	Definitions = {
		Upgrade(EQRUpgradeId::UPG_DAMAGE, TEXT("Overloaded Warhead"), TEXT("Attack damage +20% per level."), 3),
		Upgrade(EQRUpgradeId::UPG_FIRE_RATE, TEXT("Rapid Charge"), TEXT("Shot interval -12% per level."), 3),
		Upgrade(EQRUpgradeId::UPG_PIERCE, TEXT("Piercing Coil"), TEXT("Projectiles pierce one additional target."), 2),
		Upgrade(EQRUpgradeId::UPG_SPLIT, TEXT("Split Pulse"), TEXT("Hits release two reduced-damage bolts."), 2),
		Upgrade(EQRUpgradeId::UPG_CRIT, TEXT("Unstable Crystal Core"), TEXT("Critical chance +8% per level."), 3),
		Upgrade(EQRUpgradeId::UPG_DASH_CD, TEXT("Phase Cooling"), TEXT("Dash cooldown -15% per level."), 3),
		Upgrade(EQRUpgradeId::UPG_DASH_BLAST, TEXT("Phase Trail"), TEXT("Dash arrival releases a 20 damage blast."), 1),
		Upgrade(EQRUpgradeId::UPG_PULSE_CD, TEXT("Resonance Circuit"), TEXT("Radial Pulse cooldown -15% per level."), 3),
		Upgrade(EQRUpgradeId::UPG_MAX_HP, TEXT("Reinforced Shell"), TEXT("Maximum health +25 and heal 25."), 2),
		Upgrade(EQRUpgradeId::UPG_MAGNET, TEXT("Magnetic Recovery"), TEXT("Pickup radius +250 cm per level."), 2),
		Upgrade(EQRUpgradeId::UPG_PROJECTILE_SIZE, TEXT("Beam Expander"), TEXT("Projectile size +20% and damage +5%."), 2),
		Upgrade(EQRUpgradeId::UPG_MOVE_SPEED, TEXT("Vector Thruster"), TEXT("Movement speed +10% per level."), 2),
	};
	Levels.Reset();
	for (const FQRUpgradeDefinition& Definition : Definitions)
	{
		Levels.Add(Definition.Id, 0);
	}
}

void UQRUpgradeSubsystem::EnsureDefinitions() const
{
	if (Definitions.IsEmpty())
	{
		const_cast<UQRUpgradeSubsystem*>(this)->RegisterDefinitions();
	}
}

const TArray<FQRUpgradeDefinition>& UQRUpgradeSubsystem::GetDefinitions() const
{
	EnsureDefinitions();
	return Definitions;
}

const FQRUpgradeDefinition& UQRUpgradeSubsystem::GetDefinition(const EQRUpgradeId Id) const
{
	EnsureDefinitions();
	for (const FQRUpgradeDefinition& Definition : Definitions)
	{
		if (Definition.Id == Id)
		{
			return Definition;
		}
	}
	return Definitions[0];
}

int32 UQRUpgradeSubsystem::GetLevel(const EQRUpgradeId Id) const
{
	EnsureDefinitions();
	return Levels.FindRef(Id);
}

bool UQRUpgradeSubsystem::IsMaxed(const EQRUpgradeId Id) const
{
	return GetLevel(Id) >= GetDefinition(Id).MaxLevel;
}

TArray<EQRUpgradeId> UQRUpgradeSubsystem::DrawChoices(const int32 Count)
{
	EnsureDefinitions();
	TArray<EQRUpgradeId> Candidates;
	for (const FQRUpgradeDefinition& Definition : Definitions)
	{
		if (!IsMaxed(Definition.Id)) Candidates.Add(Definition.Id);
	}

	for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
	{
		const int32 SwapIndex = RuntimeRandom.RandRange(0, Index);
		Candidates.Swap(Index, SwapIndex);
	}
	Candidates.SetNum(FMath::Min(FMath::Max(0, Count), Candidates.Num()));
	return Candidates;
}

TArray<EQRUpgradeId> UQRUpgradeSubsystem::DrawChoicesWithSeed(const int32 Count, const int32 Seed) const
{
	EnsureDefinitions();
	TArray<EQRUpgradeId> Candidates;
	for (const FQRUpgradeDefinition& Definition : Definitions)
	{
		if (!IsMaxed(Definition.Id)) Candidates.Add(Definition.Id);
	}
	FRandomStream Stream(Seed);
	for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
	{
		Candidates.Swap(Index, Stream.RandRange(0, Index));
	}
	Candidates.SetNum(FMath::Min(FMath::Max(0, Count), Candidates.Num()));
	return Candidates;
}

bool UQRUpgradeSubsystem::ApplyUpgrade(const EQRUpgradeId Id, AQRPlayerPawn* Player)
{
	if (!Player || IsMaxed(Id)) return false;
	const int32 NewLevel = GetLevel(Id) + 1;
	Levels.FindOrAdd(Id) = NewLevel;
	Player->ApplyUpgrade(Id);
	if (UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()))
	{
		GI->RecordUpgrade(GetDefinition(Id).Name.ToString());
	}
	OnUpgradeApplied.Broadcast(Id, NewLevel);
	return true;
}

void UQRUpgradeSubsystem::ResetRun()
{
	EnsureDefinitions();
	for (TPair<EQRUpgradeId, int32>& Pair : Levels) Pair.Value = 0;
	if (const UQRGameInstance* GI = Cast<UQRGameInstance>(GetGameInstance()); GI && GI->IsSmokeTest())
	{
		RuntimeRandom.Initialize(GI->GetSmokeSeed());
	}
	else
	{
		RuntimeRandom.Initialize(static_cast<int32>(FPlatformTime::Cycles()));
	}
}

void UQRUpgradeSubsystem::SetLevel(const EQRUpgradeId Id, const int32 NewLevel)
{
	EnsureDefinitions();
	Levels.FindOrAdd(Id) = FMath::Clamp(NewLevel, 0, GetDefinition(Id).MaxLevel);
}

float UQRUpgradeSubsystem::GetDamageMultiplier() const
{
	return FMath::Pow(1.2f, static_cast<float>(GetLevel(EQRUpgradeId::UPG_DAMAGE)))
		* FMath::Pow(1.05f, static_cast<float>(GetLevel(EQRUpgradeId::UPG_PROJECTILE_SIZE)));
}

float UQRUpgradeSubsystem::GetFireIntervalMultiplier() const
{
	return FMath::Pow(0.88f, static_cast<float>(GetLevel(EQRUpgradeId::UPG_FIRE_RATE)));
}

float UQRUpgradeSubsystem::GetDashCooldownMultiplier() const
{
	return FMath::Pow(0.85f, static_cast<float>(GetLevel(EQRUpgradeId::UPG_DASH_CD)));
}

float UQRUpgradeSubsystem::GetPulseCooldownMultiplier() const
{
	return FMath::Pow(0.85f, static_cast<float>(GetLevel(EQRUpgradeId::UPG_PULSE_CD)));
}
