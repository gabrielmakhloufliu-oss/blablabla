#include "World/AyVillager.h"
#include "AyWorldCharacter.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Wildlife/AyWildlifeDirector.h"
#include "Dialogue/AyDialogue.h"
#include "Dialogue/AyDialogueWidget.h"
#include "UI/AyWorldMap.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"

AAyVillager::AAyVillager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(34.f, 90.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Capsule;
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Capsule);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Voice = CreateDefaultSubobject<UAudioComponent>(TEXT("Voice"));
	Voice->SetupAttachment(Capsule);
	Voice->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Voice->bAutoActivate = false;
}

void AAyVillager::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Mesh->SetRelativeRotation(FRotator(0.f, MeshYaw, 0.f));
}

void AAyVillager::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(GetUniqueID() * 7919 + 13);
	Home = GetActorLocation();
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	SetState(EAyVillagerState::Idle);
	StateDuration = Rng.FRandRange(1.f, 6.f);
	SetActorTickInterval(Rng.FRandRange(0.f, 0.02f));
}

bool AAyVillager::SnapToGround(FVector& InOut) const
{
	float Z;
	if (AAyWildlifeDirector::GroundHeight(GetWorld(), InOut, Z, nullptr, this))
	{
		InOut.Z = Z + Capsule->GetScaledCapsuleHalfHeight();
		return true;
	}
	return false;
}

void AAyVillager::SetState(EAyVillagerState NewState)
{
	State = NewState;
	StateTime = 0.f;
	UAnimSequence* Anim = NewState == EAyVillagerState::Walk ? WalkAnim.Get() : NewState == EAyVillagerState::Greet ? TalkAnim.Get() : IdleAnim.Get();
	if (!Anim)
	{
		Anim = IdleAnim.Get();
	}
	if (Anim)
	{
		Mesh->PlayAnimation(Anim, true);
		Mesh->SetPlayRate(NewState == EAyVillagerState::Walk ? WalkSpeed / FMath::Max(WalkAnimSpeed, 1.f) : 1.f);
	}
}

void AAyVillager::PickTarget()
{
	for (int32 i = 0; i < 6; ++i)
	{
		const float A = Rng.FRandRange(0.f, 2.f * UE_PI);
		const float R = Rng.FRandRange(0.3f, 1.f) * WanderRadius;
		FVector P = Home + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.f);
		if (SnapToGround(P) && FMath::Abs(P.Z - GetActorLocation().Z) < 0.35f * FVector::Dist2D(P, GetActorLocation()) + 80.f)
		{
			Target = P;
			SetState(EAyVillagerState::Walk);
			return;
		}
	}
	StateDuration = 4.f;
}

void AAyVillager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;
	GreetCooldown -= DeltaSeconds;

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float DistPlayer = Player ? FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) : 1e9f;
	if (Player && Dialogue && !bDialogueDone && State != EAyVillagerState::Talk && DistPlayer < GreetDistance)
	{
		const AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(Player);
		if (Char && !Char->IsInDialogue() && Char->SecondsSinceTravel() > 5.f)
		{
			StartDialogue();
		}
	}
	if (Player && DistPlayer < GreetDistance && State != EAyVillagerState::Greet && State != EAyVillagerState::Talk && GreetCooldown <= 0.f)
	{
		SetState(EAyVillagerState::Greet);
		GreetCooldown = 45.f;
		if (GreetingTexts.Num() > 0)
		{
			const int32 Line = Rng.RandRange(0, GreetingTexts.Num() - 1);
			if (GreetingVoices.IsValidIndex(Line) && GreetingVoices[Line])
			{
				UGameplayStatics::PlaySoundAtLocation(this, GreetingVoices[Line], GetActorLocation() + FVector(0.f, 0.f, 70.f));
				StateDuration = FMath::Max(GreetingVoices[Line]->GetDuration(), 2.5f) + 0.6f;
			}
			else
			{
				StateDuration = 3.5f;
			}
			if (AAyWorldCharacter* Char = Cast<AAyWorldCharacter>(Player))
			{
				const FText Line_ = FText::Format(NSLOCTEXT("AyVillager", "Line", "{0} : « {1} »"), DisplayName, GreetingTexts[Line]);
				Char->ShowNotice(Line_, StateDuration + 1.f);
			}
		}
		else
		{
			StateDuration = 3.f;
		}
	}

	switch (State)
	{
	case EAyVillagerState::Talk:
	{
		if (Player)
		{
			const FVector To = Player->GetActorLocation() - GetActorLocation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, To.Rotation().Yaw, 0.f), DeltaSeconds, 4.f));
		}
		if (PostLineDelay >= 0.f)
		{
			PostLineDelay -= DeltaSeconds;
			if (PostLineDelay < 0.f)
			{
				if (bPlayerSpeaking) { FinishPlayerReply(); } else { OnLineFinished(); }
			}
		}
		else if (LineTimeLeft > 0.f)
		{
			LineTimeLeft -= DeltaSeconds;
			if (LineTimeLeft <= 0.f)
			{
				PostLineDelay = 0.45f;
			}
		}
		break;
	}
	case EAyVillagerState::Greet:
	{
		if (Player)
		{
			const FVector To = Player->GetActorLocation() - GetActorLocation();
			const FRotator Want(0.f, To.Rotation().Yaw, 0.f);
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, DeltaSeconds, 4.f));
		}
		if (StateTime > StateDuration)
		{
			SetState(EAyVillagerState::Idle);
			StateDuration = Rng.FRandRange(4.f, 8.f);
		}
		break;
	}
	case EAyVillagerState::Idle:
	{
		if (StateTime > StateDuration && WanderRadius > 50.f && DistPlayer > GreetDistance * 1.5f)
		{
			PickTarget();
		}
		break;
	}
	case EAyVillagerState::Walk:
	{
		FVector Loc = GetActorLocation();
		FVector To = Target - Loc;
		To.Z = 0.f;
		const float D = To.Size();
		if (D < 40.f || StuckTime > 2.5f)
		{
			StuckTime = 0.f;
			SetState(EAyVillagerState::Idle);
			StateDuration = Rng.FRandRange(4.f, 12.f);
			break;
		}
		const FVector Dir = To / D;
		const FRotator Want(0.f, Dir.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, DeltaSeconds, 3.f));
		FVector Next = Loc + GetActorForwardVector() * WalkSpeed * DeltaSeconds;
		if (!SnapToGround(Next))
		{
			StuckTime += DeltaSeconds;
			break;
		}
		FHitResult Hit;
		SetActorLocation(Next, true, &Hit);
		StuckTime = Hit.bBlockingHit ? StuckTime + DeltaSeconds : 0.f;
		break;
	}
	}
}

void AAyVillager::StartDialogue()
{
	AAyWorldCharacter* P = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr;
	if (!Dialogue || !PC)
	{
		bDialogueDone = true;
		return;
	}
	SetState(EAyVillagerState::Talk);
	GreetCooldown = 60.f;
	if (DialogueWidgetClass)
	{
		Widget = CreateWidget<UAyDialogueWidget>(PC, DialogueWidgetClass);
		if (Widget)
		{
			Widget->AddToViewport(15);
			Widget->OnChoice.AddUObject(this, &AAyVillager::HandleChoice);
			Widget->OnAdvance.AddUObject(this, &AAyVillager::HandleAdvance);
		}
	}
	P->BeginDialogue(this, Widget);
	PlayLine(Dialogue->StartLine);
}

float AAyVillager::VoiceDuration(USoundBase* Sound, const FText& Text) const
{
	const float D = Sound ? Sound->GetDuration() : 0.f;
	return (D > 0.1f && D < 60.f) ? D : FMath::Max(1.8f, Text.ToString().Len() / 14.f);
}

void AAyVillager::PlayLine(FName LineId)
{
	const FAyDialogueLine* L = Dialogue ? Dialogue->FindLine(LineId) : nullptr;
	if (!L)
	{
		EndDialogue();
		return;
	}
	CurrentLine = LineId;
	bPlayerSpeaking = false;
	bWaitingChoice = false;
	PostLineDelay = -1.f;
	if (Widget)
	{
		Widget->ShowLine(Dialogue->SpeakerName, L->Text, false);
	}
	Voice->Stop();
	if (L->Voice)
	{
		Voice->SetSound(L->Voice);
		Voice->Play();
	}
	LineTimeLeft = VoiceDuration(L->Voice, L->Text);
	if (TalkAnim)
	{
		Mesh->PlayAnimation(TalkAnim, true);
	}
}

void AAyVillager::OnLineFinished()
{
	const FAyDialogueLine* L = Dialogue ? Dialogue->FindLine(CurrentLine) : nullptr;
	if (!L)
	{
		EndDialogue();
		return;
	}
	if (IdleAnim)
	{
		Mesh->PlayAnimation(IdleAnim, true);
	}
	if (!L->Event.IsNone())
	{
		FireEvent(L->Event);
		if (L->Event == TEXT("End"))
		{
			return;
		}
	}
	if (L->Choices.Num() > 0)
	{
		bWaitingChoice = true;
		if (Widget)
		{
			Widget->RevealAll();
			TArray<FText> Texts;
			for (const FAyDialogueChoice& Ch : L->Choices)
			{
				Texts.Add(Ch.Text);
			}
			Widget->ShowChoices(Texts);
		}
		return;
	}
	if (!L->Next.IsNone())
	{
		PlayLine(L->Next);
	}
	else
	{
		EndDialogue();
	}
}

void AAyVillager::HandleChoice(int32 Index)
{
	const FAyDialogueLine* L = Dialogue ? Dialogue->FindLine(CurrentLine) : nullptr;
	if (!bWaitingChoice || !L || !L->Choices.IsValidIndex(Index))
	{
		return;
	}
	const FAyDialogueChoice& Ch = L->Choices[Index];
	bWaitingChoice = false;
	bPlayerSpeaking = true;
	PendingNext = Ch.Next;
	if (Widget)
	{
		Widget->ShowLine(Dialogue->PlayerName, Ch.Text, true);
	}
	Voice->Stop();
	if (Ch.Voice)
	{
		UGameplayStatics::PlaySound2D(this, Ch.Voice, 1.f);
	}
	LineTimeLeft = VoiceDuration(Ch.Voice, Ch.Text);
	PostLineDelay = -1.f;
}

void AAyVillager::HandleAdvance()
{
	if (bWaitingChoice)
	{
		return;
	}
	if (Widget && Widget->IsRevealing())
	{
		Widget->RevealAll();
		return;
	}
	Voice->Stop();
	LineTimeLeft = 0.f;
	PostLineDelay = 0.05f;
}

void AAyVillager::FinishPlayerReply()
{
	bPlayerSpeaking = false;
	if (!PendingNext.IsNone())
	{
		PlayLine(PendingNext);
	}
	else
	{
		EndDialogue();
	}
}

void AAyVillager::FireEvent(FName Event)
{
	if (Event == TEXT("RevealMap"))
	{
		if (UAyMapSubsystem* Sub = UAyMapSubsystem::Get(GetWorld()))
		{
			Sub->RevealAll();
		}
		bMapGiven = true;
	}
	else if (Event == TEXT("End"))
	{
		EndDialogue();
	}
}

void AAyVillager::EndDialogue()
{
	if (bDialogueDone)
	{
		return;
	}
	bDialogueDone = true;
	Voice->FadeOut(0.3f, 0.f);
	if (AAyWorldCharacter* P = Cast<AAyWorldCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		P->EndDialogue();
		if (bMapGiven)
		{
			P->ShowNotice(NSLOCTEXT("AyVillager", "MapGift", "Carte des éclaireurs : toutes les régions sont révélées (M)"), 6.f);
		}
	}
	if (Widget)
	{
		UAyDialogueWidget* W = Widget;
		Widget = nullptr;
		W->FadeOutThen([W]() { W->RemoveFromParent(); });
	}
	SetState(EAyVillagerState::Idle);
	StateDuration = 6.f;
}
