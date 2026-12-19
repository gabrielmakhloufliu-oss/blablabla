#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AySurvivalComponent.generated.h"

DECLARE_MULTICAST_DELEGATE(FAyOnDeath);

UENUM(BlueprintType)
enum class EAyVital : uint8
{
	Health,
	Hunger,
	Stamina
};

UCLASS(ClassGroup=(AyWorld), meta=(BlueprintSpawnableComponent))
class AYWORLD_API UAySurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAySurvivalComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="1"))
	float MaxHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="1"))
	float MaxHunger = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="1"))
	float MaxStamina = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float HungerDrainPerMinute = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float SprintHungerMultiplier = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float StarvationDamagePerMinute = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float HealthRegenPerMinute = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="0", ClampMax="1"))
	float HealthRegenHungerFraction = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float StaminaDrainPerSecond = 12.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float StaminaRegenPerSecond = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float StaminaRegenDelay = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival", meta=(ClampMin="0", ClampMax="1"))
	float StaminaRecoverFraction = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float FallDamageMinSpeed = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float FallDamageLethalSpeed = 2300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AyWorld|Survival")
	float GaugeHideDelay = 3.f;

	UFUNCTION(BlueprintPure, Category="AyWorld|Survival")
	float GetFraction(EAyVital Vital) const;

	float GetNotFullSince(EAyVital Vital) const { return NotFullSince[(int32)Vital]; }
	float GetFullSince(EAyVital Vital) const { return FullSince[(int32)Vital]; }
	bool IsFull(EAyVital Vital) const;

	UFUNCTION(BlueprintPure, Category="AyWorld|Survival")
	bool CanSprint() const { return !bExhausted && !bDead && Stamina > 0.f; }

	void SetSprinting(bool bActive) { bSprintingNow = bActive; }

	UFUNCTION(BlueprintCallable, Category="AyWorld|Survival")
	void ApplyDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Survival")
	void Heal(float Amount);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Survival")
	void Eat(float HungerAmount);

	void ApplyFallDamage(float FallSpeed);

	UFUNCTION(BlueprintCallable, Category="AyWorld|Survival")
	void ResetVitals();

	UFUNCTION(BlueprintCallable, Category="AyWorld|Survival")
	void SetFractions(float HealthFraction, float HungerFraction, float StaminaFraction);

	UFUNCTION(BlueprintPure, Category="AyWorld|Survival")
	bool IsDead() const { return bDead; }

	FAyOnDeath OnDeath;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	float Max(EAyVital Vital) const;
	void UpdateFullState();
	float Now() const;

	float Health = 100.f;
	float Hunger = 100.f;
	float Stamina = 100.f;

	bool bSprintingNow = false;
	bool bExhausted = false;
	bool bDead = false;
	float LastSprintTime = -100.f;

	float FullSince[3] = { -1000.f, -1000.f, -1000.f };
	float NotFullSince[3] = { -1000.f, -1000.f, -1000.f };
	bool bWasFull[3] = { true, true, true };
};
