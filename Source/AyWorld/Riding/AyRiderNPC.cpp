#include "Riding/AyRiderNPC.h"
#include "Riding/AyHorse.h"
#include "Riding/AyObstacleGrid.h"
#include "Dialogue/AyDialogue.h"
#include "Dialogue/AyDialogueWidget.h"
#include "Wildlife/AyWildlifeDirector.h"
#include "AyWorldCharacter.h"
#include "AyWorld.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "CableComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Landscape.h"
#include "Sound/SoundBase.h"

void FAyRiderAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UAyRiderAnimInstance* Inst = Cast<UAyRiderAnimInstance>(InAnimInstance);
	if (!Inst)
	{
		return;
	}
	Set = Inst->Set;
	Time += DeltaSeconds;
	const float A = 1.f - FMath::Exp(-4.f * DeltaSeconds);
	TalkWeight = FMath::Lerp(TalkWeight, Inst->TalkTarget, A);
	WaveWeight = FMath::Lerp(WaveWeight, Inst->WaveTarget, 1.f - FMath::Exp(-6.f * DeltaSeconds));
	WaveTime = Inst->WaveStartTime >= 0.f ? Inst->GetWorld()->GetTimeSeconds() - Inst->WaveStartTime : 0.f;
	LookYaw = FMath::Lerp(LookYaw, FMath::Clamp(Inst->LookYaw, -80.f, 80.f), A);
	LookPitch = FMath::Lerp(LookPitch, FMath::Clamp(Inst->LookPitch, -30.f, 30.f), A);
}

bool FAyRiderAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Set.Sit)
	{
		Output.ResetToRefPose();
		return true;
	}
	auto Sample = [&Output](const UAnimSequence* Anim, float T, FCompactPose& OutPose, FBlendedCurve& Curve, UE::Anim::FStackAttributeContainer& Attr)
	{
		OutPose.SetBoneContainer(&Output.Pose.GetBoneContainer());
		Curve.InitFrom(Output.Curve);
		FAnimationPoseData Data(OutPose, Curve, Attr);
		Anim->GetAnimationPose(Data, FAnimExtractContext(double(FMath::Fmod(T, FMath::Max(Anim->GetPlayLength(), 0.05f))), false));
	};
	{
		FAnimationPoseData Data(Output);
		Set.Sit->GetAnimationPose(Data, FAnimExtractContext(double(FMath::Fmod(Time, FMath::Max(Set.Sit->GetPlayLength(), 0.05f))), false));
	}
	if (Set.SitTalk && TalkWeight > 0.01f)
	{
		FCompactPose P; FBlendedCurve C; UE::Anim::FStackAttributeContainer At;
		Sample(Set.SitTalk, Time, P, C, At);
		for (FCompactPoseBoneIndex B : Output.Pose.ForEachBoneIndex())
		{
			FTransform T = Output.Pose[B];
			T.BlendWith(P[B], TalkWeight);
			Output.Pose[B] = T;
		}
	}
	if (Set.Wave && WaveWeight > 0.01f)
	{
		FCompactPose P; FBlendedCurve C; UE::Anim::FStackAttributeContainer At;
		Sample(Set.Wave, WaveTime, P, C, At);
		AyRiderPose::BlendSubtree(Output.Pose, P, Set.UpperBodyRoot, WaveWeight);
	}
	AyRiderPose::Apply(Output.Pose, Set.Legs, 1.f);
	AyRiderPose::AddLook(Output.Pose, Set.NeckBone, LookYaw * 0.45f, LookPitch * 0.4f, Set.Legs.MeshForward);
	AyRiderPose::AddLook(Output.Pose, Set.HeadBone, LookYaw * 0.55f, LookPitch * 0.6f, Set.Legs.MeshForward);
	return true;
}

AAyRiderNPC::AAyRiderNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Rope = CreateDefaultSubobject<UCableComponent>(TEXT("Rope"));
	Rope->SetupAttachment(Mesh);
	Rope->CableLength = 380.f;
	Rope->NumSegments = 14;
	Rope->CableWidth = 2.2f;
	Rope->NumSides = 5;
	Rope->SolverIterations = 6;
	Rope->bEnableStiffness = true;
	Rope->SetVisibility(false);

	Voice = CreateDefaultSubobject<UAudioComponent>(TEXT("Voice"));
	Voice->SetupAttachment(Mesh);
	Voice->bAutoActivate = false;
	Voice->bAllowSpatialization = false;
}

void AAyRiderNPC::BeginPlay()
{
	Super::BeginPlay();
	if (RiderMesh)
	{
		Mesh->SetSkeletalMesh(RiderMesh);
	}
	Mesh->SetRelativeRotation(FRotator(0.f, MeshYaw, 0.f));
	Mesh->SetAnimInstanceClass(UAyRiderAnimInstance::StaticClass());
	AnimInstance = Cast<UAyRiderAnimInstance>(Mesh->GetAnimInstance());
	if (AnimInstance)
	{
		AnimInstance->Set = Anims;
	}
	if (RopeMaterial)
	{
		Rope->SetMaterial(0, RopeMaterial);
	}
}

void AAyRiderNPC::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	if (AAyHorse* M = Mount.Get())
	{
		M->Destroy();
	}
	Super::EndPlay(Reason);
}

namespace
{
	bool IsRidePathClear(UWorld* World, const FVector& From, const FVector& To)
	{
		const AAyWildlifeDirector* Dir = AAyWildlifeDirector::Get(World);
		const float Len = FVector::Dist2D(From, To);
		const int32 Steps = FMath::Max(2, FMath::CeilToInt(Len / 500.f));
		float PrevZ = 0.f;
		FVector Prev = From;
		FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(AyRiderPath), false);
		for (int32 i = 0; i <= Steps; ++i)
		{
			const FVector P = FMath::Lerp(From, To, float(i) / Steps);
			float Z;
			FVector N;
			if (!AAyWildlifeDirector::GroundHeight(World, P, Z, &N))
			{
				return false;
			}
			if (N.Z < FMath::Cos(FMath::DegreesToRadians(36.f)))
			{
				return false;
			}
			if (Dir)
			{
				const FAyWaterInfo W = Dir->QueryWater(P, 100.f);
				if (W.bInWater && W.SurfaceZ - Z > 90.f)
				{
					return false;
				}
			}
			const FVector Here(P.X, P.Y, Z);
			if (i > 0)
			{
				if (FMath::Abs(Z - PrevZ) > 500.f * 0.65f)
				{
					return false;
				}
				TArray<FHitResult> Hits;
				World->SweepMultiByObjectType(Hits, Prev + FVector(0, 0, 130.f), Here + FVector(0, 0, 130.f), FQuat::Identity, Objects, FCollisionShape::MakeSphere(70.f), Query);
				for (const FHitResult& H : Hits)
				{
					const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(H.GetComponent());
					if (H.bBlockingHit && SMC && SMC->GetStaticMesh() && !Cast<ALandscapeProxy>(H.GetActor()))
					{
						return false;
					}
				}
			}
			if (i > 0)
			{
				if (const UAyObstacleGrid* Trees = UAyObstacleGrid::Get(World); Trees && Trees->SweepBlocked(Prev, Here, 110.f))
				{
					return false;
				}
			}
			Prev = Here;
			PrevZ = Z;
		}
		return true;
	}
}

AAyRiderNPC* AAyRiderNPC::LaunchEvent(UWorld* World, TSubclassOf<AAyRiderNPC> Class, AAyWorldCharacter* InPlayer)
{
	if (!World || !Class || !InPlayer)
	{
		return nullptr;
	}
	const AAyRiderNPC* CDO = Class->GetDefaultObject<AAyRiderNPC>();
	const FVector P = InPlayer->GetActorLocation();
	const float ViewYaw = InPlayer->GetControlRotation().Yaw;
	FVector Best = FVector::ZeroVector;
	float BestScore = -1.f;
	for (float Dist = CDO->SpawnDistance.X; Dist >= CDO->SpawnDistance.Y; Dist -= 3000.f)
	{
		for (int32 a = 0; a < 24; ++a)
		{
			const float Ang = ViewYaw + a * 15.f;
			const FVector Dir = FRotator(0.f, Ang, 0.f).Vector();
			const FVector C = P + Dir * Dist;
			const FVector Stop = P + Dir * CDO->StopDistance;
			if (!IsRidePathClear(World, C, Stop))
			{
				continue;
			}
			const float Facing = FMath::Cos(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(ViewYaw, Ang)));
			const float Score = Dist / CDO->SpawnDistance.X + 0.35f * Facing;
			if (Score > BestScore)
			{
				BestScore = Score;
				Best = C;
			}
		}
		if (BestScore > 0.f)
		{
			break;
		}
	}
	if (BestScore < 0.f)
	{
		Best = P - InPlayer->GetActorForwardVector() * CDO->SpawnDistance.Y;
		UE_LOG(LogAyWorld, Warning, TEXT("Cavalier : aucun trajet dégagé, arrivée de secours"));
	}
	float Z = P.Z;
	AAyWildlifeDirector::GroundHeight(World, Best, Z);
	const FVector SpawnLoc(Best.X, Best.Y, Z);
	const FVector ToPlayer = (P - SpawnLoc).GetSafeNormal2D();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAyRiderNPC* Rider = World->SpawnActor<AAyRiderNPC>(Class, SpawnLoc, ToPlayer.Rotation(), Params);
	if (Rider)
	{
		Rider->Setup(InPlayer, SpawnLoc - ToPlayer * 30000.f);
		UE_LOG(LogAyWorld, Log, TEXT("Cavalier : arrivée depuis %s (%.0f m)"), *SpawnLoc.ToString(), FVector::Dist2D(SpawnLoc, P) / 100.f);
	}
	return Rider;
}

void AAyRiderNPC::Setup(AAyWorldCharacter* InPlayer, const FVector& DepartTarget)
{
	Player = InPlayer;
	DepartGoal = DepartTarget;
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot(0.f, GetActorRotation().Yaw, 0.f);
	if (MountClass)
	{
		Mount = World->SpawnActor<AAyHorse>(MountClass, GetActorLocation(), Rot, Params);
	}
	if (GiftHorseClass && Mount.IsValid())
	{
		const FVector Behind = GetActorLocation() - Rot.Vector() * 320.f + FRotationMatrix(Rot).GetUnitAxis(EAxis::Y) * 160.f;
		GiftHorse = World->SpawnActor<AAyHorse>(GiftHorseClass, Behind, Rot, Params);
		if (GiftHorse.IsValid())
		{
			GiftHorse->SetLeader(Mount.Get(), 380.f);
			GiftHorse->bRideable = false;
		}
	}
	if (AAyHorse* M = Mount.Get())
	{
		AddTickPrerequisiteActor(M);
		M->SetGoal(InPlayer->GetActorLocation(), M->GallopSpeed, StopDistance);
		if (GiftHorse.IsValid())
		{
			Rope->SetAttachEndToComponent(GiftHorse->GetMesh(), GiftHorse->HeadBone);
			Rope->EndLocation = FVector::ZeroVector;
			Rope->bAttachEnd = true;
			Rope->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, RopeHandBone);
			Rope->SetVisibility(true);
		}
	}
	Phase = EAyRiderPhase::Approach;
	PhaseTime = 0.f;
	FollowSeat();
}

FVector AAyRiderNPC::GetHeadLocation() const
{
	if (Mesh->GetSkeletalMeshAsset() && Mesh->GetBoneIndex(Anims.HeadBone) != INDEX_NONE)
	{
		return Mesh->GetSocketLocation(Anims.HeadBone);
	}
	return GetActorLocation() + FVector(0.f, 0.f, 80.f);
}

void AAyRiderNPC::FollowSeat()
{
	const AAyHorse* M = Mount.Get();
	if (!M)
	{
		return;
	}
	if (Mesh->GetSkeletalMeshAsset() && Mesh->GetBoneIndex(HipsBone) != INDEX_NONE)
	{
		HipsOffset = FMath::Lerp(HipsOffset, Mesh->GetRelativeTransform().TransformPosition(Mesh->GetSocketTransform(HipsBone, RTS_Component).GetLocation()), 0.25f);
	}
	const FTransform Seat = M->GetSeatTransform();
	const FQuat Rot = Seat.GetRotation();
	SetActorLocationAndRotation(Seat.GetLocation() + Rot.RotateVector(SeatAdjust) - Rot.RotateVector(HipsOffset), Rot);
}

void AAyRiderNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PhaseTime += DeltaSeconds;
	FollowSeat();
	AAyHorse* M = Mount.Get();
	AAyWorldCharacter* P = Player.Get();
	if (!M || !P)
	{
		if (Phase != EAyRiderPhase::Gone)
		{
			Destroy();
		}
		return;
	}
	const FVector ToPlayer = P->GetActorLocation() - GetActorLocation();
	const float Dist = ToPlayer.Size2D();

	if (AnimInstance)
	{
		const FVector Eye = P->GetActorLocation() + FVector(0, 0, 60.f);
		const FVector D = Eye - GetHeadLocation();
		const float YawTo = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
		const bool bLook = Phase != EAyRiderPhase::Depart && Dist < 4000.f;
		AnimInstance->LookYaw = bLook ? FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, YawTo) : 0.f;
		AnimInstance->LookPitch = bLook ? FMath::RadiansToDegrees(FMath::Atan2(D.Z, D.Size2D())) : 0.f;
	}

	switch (Phase)
	{
	case EAyRiderPhase::Approach:
	{
		M->SetGoal(P->GetActorLocation(), M->GallopSpeed, StopDistance);
		if (!bCalledOut && Dist < 6000.f)
		{
			bCalledOut = true;
			M->PlayWhinny();
		}
		StuckTime = M->GetSpeed() < 40.f ? StuckTime + DeltaSeconds : 0.f;
		const bool bCloseEnough = Dist < StopDistance * 2.6f && StuckTime > 1.2f;
		if ((Dist < StopDistance + 250.f && M->GetSpeed() < 60.f) || bCloseEnough)
		{
			Phase = EAyRiderPhase::Halt;
			PhaseTime = 0.f;
			M->SetDrive(EAyHorseDrive::Idle);
		}
		else if (StuckTime > 15.f || PhaseTime > 90.f)
		{
			StuckTime = 0.f;
			const FVector Near = P->GetActorLocation() - ToPlayer.GetSafeNormal2D() * StopDistance;
			float Z = Near.Z;
			AAyWildlifeDirector::GroundHeight(GetWorld(), Near, Z);
			M->SetActorLocation(FVector(Near.X, Near.Y, Z));
			PhaseTime = 80.f;
		}
		break;
	}
	case EAyRiderPhase::Halt:
		if (PhaseTime > 0.8f)
		{
			StartDialogue();
		}
		break;
	case EAyRiderPhase::Talk:
		if (PostLineDelay >= 0.f)
		{
			PostLineDelay -= DeltaSeconds;
			if (PostLineDelay < 0.f)
			{
				if (bPlayerSpeaking)
				{
					FinishPlayerReply();
				}
				else
				{
					OnLineFinished();
				}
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
	case EAyRiderPhase::Farewell:
		if (AnimInstance)
		{
			AnimInstance->WaveTarget = PhaseTime < 2.6f ? 1.f : 0.f;
		}
		if (PhaseTime > 2.2f)
		{
			Phase = EAyRiderPhase::Depart;
			PhaseTime = 0.f;
			M->SetGoal(DepartGoal, M->GallopSpeed, 200.f);
			M->PlayWhinny();
		}
		break;
	case EAyRiderPhase::Depart:
		M->SetGoal(DepartGoal, M->GallopSpeed, 200.f);
		if ((Dist > VanishDistance && !M->GetMesh()->WasRecentlyRendered(1.f)) || PhaseTime > 120.f || FVector::Dist2D(M->GetActorLocation(), DepartGoal) < 400.f)
		{
			Phase = EAyRiderPhase::Gone;
			Destroy();
		}
		break;
	default:
		break;
	}
}

void AAyRiderNPC::StartDialogue()
{
	Phase = EAyRiderPhase::Talk;
	PhaseTime = 0.f;
	AAyWorldCharacter* P = Player.Get();
	APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr;
	if (!Dialogue || !PC)
	{
		FireEvent(TEXT("GiveHorse"));
		FireEvent(TEXT("End"));
		return;
	}
	if (DialogueWidgetClass)
	{
		Widget = CreateWidget<UAyDialogueWidget>(PC, DialogueWidgetClass);
		if (Widget)
		{
			Widget->AddToViewport(15);
			Widget->OnChoice.AddUObject(this, &AAyRiderNPC::HandleChoice);
			Widget->OnAdvance.AddUObject(this, &AAyRiderNPC::HandleAdvance);
		}
	}
	P->BeginDialogue(this, Widget);
	PlayLine(Dialogue->StartLine);
}

float AAyRiderNPC::VoiceDuration(USoundBase* Sound, const FText& Text) const
{
	const float D = Sound ? Sound->GetDuration() : 0.f;
	return (D > 0.1f && D < 60.f) ? D : FMath::Max(1.8f, Text.ToString().Len() / 14.f);
}

void AAyRiderNPC::PlayLine(FName LineId)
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
	if (AnimInstance)
	{
		AnimInstance->TalkTarget = 1.f;
	}
}

void AAyRiderNPC::OnLineFinished()
{
	const FAyDialogueLine* L = Dialogue ? Dialogue->FindLine(CurrentLine) : nullptr;
	if (!L)
	{
		EndDialogue();
		return;
	}
	if (AnimInstance)
	{
		AnimInstance->TalkTarget = 0.25f;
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
			for (const FAyDialogueChoice& C : L->Choices)
			{
				Texts.Add(C.Text);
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

void AAyRiderNPC::HandleChoice(int32 Index)
{
	const FAyDialogueLine* L = Dialogue ? Dialogue->FindLine(CurrentLine) : nullptr;
	if (!bWaitingChoice || !L || !L->Choices.IsValidIndex(Index))
	{
		return;
	}
	const FAyDialogueChoice& C = L->Choices[Index];
	bWaitingChoice = false;
	bPlayerSpeaking = true;
	PendingNext = C.Next;
	if (Widget)
	{
		Widget->ShowLine(Dialogue->PlayerName, C.Text, true);
	}
	Voice->Stop();
	if (C.Voice)
	{
		UGameplayStatics::PlaySound2D(this, C.Voice, 1.f);
	}
	LineTimeLeft = VoiceDuration(C.Voice, C.Text);
	PostLineDelay = -1.f;
	if (AnimInstance)
	{
		AnimInstance->TalkTarget = 0.f;
	}
}

void AAyRiderNPC::HandleAdvance()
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

void AAyRiderNPC::FinishPlayerReply()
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

void AAyRiderNPC::FireEvent(FName Event)
{
	if (Event == TEXT("GiveHorse"))
	{
		ReleaseRope();
		if (AAyHorse* G = GiftHorse.Get())
		{
			G->SetLeader(nullptr, 0.f);
			G->SetDrive(EAyHorseDrive::Idle);
			G->bRideable = true;
			G->PlaySnort();
		}
	}
	else if (Event == TEXT("End"))
	{
		EndDialogue();
	}
}

void AAyRiderNPC::ReleaseRope()
{
	Rope->SetVisibility(false);
	Rope->bAttachEnd = false;
}

void AAyRiderNPC::EndDialogue()
{
	if (bDialogueDone)
	{
		return;
	}
	bDialogueDone = true;
	Voice->FadeOut(0.3f, 0.f);
	if (GiftHorse.IsValid() && !GiftHorse->bRideable)
	{
		FireEvent(TEXT("GiveHorse"));
	}
	if (AAyWorldCharacter* P = Player.Get())
	{
		P->EndDialogue();
		if (AAyHorse* G = GiftHorse.Get())
		{
			P->SetOwnedHorse(G);
		}
	}
	if (Widget)
	{
		UAyDialogueWidget* W = Widget;
		Widget = nullptr;
		W->FadeOutThen([W]() { W->RemoveFromParent(); });
	}
	if (AnimInstance)
	{
		AnimInstance->TalkTarget = 0.f;
		AnimInstance->WaveTarget = 1.f;
		AnimInstance->WaveStartTime = GetWorld()->GetTimeSeconds();
	}
	Phase = EAyRiderPhase::Farewell;
	PhaseTime = 0.f;
}
