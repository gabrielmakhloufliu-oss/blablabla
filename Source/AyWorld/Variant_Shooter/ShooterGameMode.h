#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShooterGameMode.generated.h"

class UShooterUI;

UCLASS(abstract)
class AYWORLD_API AShooterGameMode : public AGameModeBase
{
	GENERATED_BODY()

protected:

	UPROPERTY(EditAnywhere, Category="Shooter")
	TSubclassOf<UShooterUI> ShooterUIClass;

	TObjectPtr<UShooterUI> ShooterUI;

	TMap<uint8, int32> TeamScores;

protected:

	UPROPERTY(EditDefaultsOnly, Category="Local Multiplayer", meta = (ClampMin = 1, ClampMax = 4))
	int32 NumberOfLocalPlayers = 1;

	int32 CurrentPlayerStartAssignment = 0;

protected:

	virtual void BeginPlay() override;

	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

public:

	void IncrementTeamScore(uint8 TeamByte);

	bool ShouldSpawnEnemyNPCs() const;
};
