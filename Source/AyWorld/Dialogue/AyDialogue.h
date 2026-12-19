#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AyDialogue.generated.h"

class USoundBase;

USTRUCT(BlueprintType)
struct FAyDialogueChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TObjectPtr<USoundBase> Voice;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FName Next;
};

USTRUCT(BlueprintType)
struct FAyDialogueLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TObjectPtr<USoundBase> Voice;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TArray<FAyDialogueChoice> Choices;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FName Next;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FName Event;
};

UCLASS(BlueprintType)
class AYWORLD_API UAyDialogueAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FText SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FText PlayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FName StartLine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TArray<FAyDialogueLine> Lines;

	const FAyDialogueLine* FindLine(FName Id) const
	{
		return Lines.FindByPredicate([Id](const FAyDialogueLine& L) { return L.Id == Id; });
	}
};
