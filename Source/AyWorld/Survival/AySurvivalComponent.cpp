#include "Survival/AySurvivalComponent.h"

#include "Engine/World.h"
#include "AyWorld.h"

UAySurvivalComponent::UAySurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

float UAySurvivalComponent::Now() const
{
	const UWorld* W = GetWorld();
	return W ? W->GetTimeSeconds() : 0.f;
}

float UAySurvivalComponent::Max(EAyVital Vital) const
{
	switch (Vital)
	{
	case EAyVital::Health: return MaxHealth;
	case EAyVital::Hunger: return MaxHunger;
	default: return MaxStamina;
	}
}

float UAySurvivalComponent::GetFraction(EAyVital Vital) const
{
	const float V = Vital == EAyVital::Health ? Health : Vital == EAyVital::Hunger ? Hunger : Stamina;
	return FMath::Clamp(V / FMath::Max(Max(Vital), 1.f), 0.f, 1.f);
}

bool UAySurvivalComponent::IsFull(EAyVital Vital) const
{
	return GetFraction(Vital) >= 0.999f;
}

void UAySurvivalComponent::UpdateFullState()
{
	const float T = Now();
	for (int32 i = 0; i < 3; ++i)
	{
		const bool bFull = IsFull((EAyVital)i);
		if (bFull != bWasFull[i])
		{
			(bFull ? FullSince[i] : NotFullSince[i]) = T;
			bWasFull[i] = bFull;
		}
	}
}

void UAySurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bDead)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaTime, 0.1f);
	const float T = Now();

	const float HungerRate = HungerDrainPerMinute / 60.f * (bSprintingNow ? SprintHungerMultiplier : 1.f);
	Hunger = FMath::Max(Hunger - HungerRate * Dt, 0.f);
	if (Hunger <= 0.f)
	{
		ApplyDamage(StarvationDamagePerMinute / 60.f * Dt);
	}
	else if (Hunger >= HealthRegenHungerFraction * MaxHunger)
	{
		Health = FMath::Min(Health + HealthRegenPerMinute / 60.f * Dt, MaxHealth);
	}

	if (bSprintingNow && CanSprint())
	{
		Stamina = FMath::Max(Stamina - StaminaDrainPerSecond * Dt, 0.f);
		LastSprintTime = T;
		if (Stamina <= 0.f)
		{
			bExhausted = true;
		}
	}
	else if (T - LastSprintTime >= StaminaRegenDelay)
	{
		Stamina = FMath::Min(Stamina + StaminaRegenPerSecond * Dt, MaxStamina);
	}
	if (bExhausted && Stamina >= StaminaRecoverFraction * MaxStamina)
	{
		bExhausted = false;
	}
	UpdateFullState();
}

void UAySurvivalComponent::ApplyDamage(float Amount)
{
	if (bDead || Amount <= 0.f)
	{
		return;
	}
	Health = FMath::Max(Health - Amount, 0.f);
	UpdateFullState();
	if (Health <= 0.f)
	{
		bDead = true;
		UE_LOG(LogAyWorld, Log, TEXT("Survie : mort"));
		OnDeath.Broadcast();
	}
}

void UAySurvivalComponent::Heal(float Amount)
{
	if (!bDead)
	{
		Health = FMath::Clamp(Health + Amount, 0.f, MaxHealth);
		UpdateFullState();
	}
}

void UAySurvivalComponent::Eat(float HungerAmount)
{
	Hunger = FMath::Clamp(Hunger + HungerAmount, 0.f, MaxHunger);
	UpdateFullState();
}

void UAySurvivalComponent::ApplyFallDamage(float FallSpeed)
{
	if (FallSpeed <= FallDamageMinSpeed)
	{
		return;
	}
	const float A = (FallSpeed - FallDamageMinSpeed) / FMath::Max(FallDamageLethalSpeed - FallDamageMinSpeed, 1.f);
	ApplyDamage(MaxHealth * FMath::Pow(FMath::Clamp(A, 0.f, 1.f), 1.5f));
}

void UAySurvivalComponent::ResetVitals()
{
	Health = MaxHealth;
	Hunger = MaxHunger;
	Stamina = MaxStamina;
	bExhausted = false;
	bDead = false;
	UpdateFullState();
}

void UAySurvivalComponent::SetFractions(float HealthFraction, float HungerFraction, float StaminaFraction)
{
	Health = MaxHealth * FMath::Clamp(HealthFraction, 0.f, 1.f);
	Hunger = MaxHunger * FMath::Clamp(HungerFraction, 0.f, 1.f);
	Stamina = MaxStamina * FMath::Clamp(StaminaFraction, 0.f, 1.f);
	bDead = false;
	UpdateFullState();
	if (Health <= 0.f)
	{
		Health = 1.f;
	}
}
