#include "Wildlife/AyCreatureAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"

namespace
{
	const TCHAR* LegPrefix[4] = { TEXT("fl"), TEXT("fr"), TEXT("hl"), TEXT("hr") };
	const TCHAR* LegPart[5] = { TEXT("upper"), TEXT("lower"), TEXT("foot"), TEXT("toe"), TEXT("end") };
	const TCHAR* WingSide[2] = { TEXT("l"), TEXT("r") };
	const TCHAR* WingPart[4] = { TEXT("upper"), TEXT("lower"), TEXT("hand"), TEXT("end") };

	const float WalkOffsets[4] = { 0.25f, 0.75f, 0.f, 0.5f };
	const float TrotOffsets[4] = { 0.5f, 0.f, 0.f, 0.5f };
	const float GallopOffsets[4] = { 0.6f, 0.7f, 0.f, 0.1f };
	const float BoundOffsets[4] = { 0.55f, 0.6f, 0.f, 0.05f };

	float Frac(float X) { return X - FMath::FloorToFloat(X); }

	float LerpPhase(float A, float B, float T)
	{
		float D = B - A;
		D -= FMath::RoundToFloat(D);
		return Frac(A + D * T);
	}

	FQuat FrameDelta(const FVector& ARef, const FVector& NRef, const FVector& ANew, const FVector& NNew)
	{
		const FQuat From = FRotationMatrix::MakeFromXY(ARef, NRef).ToQuat();
		const FQuat To = FRotationMatrix::MakeFromXY(ANew, NNew).ToQuat();
		return To * From.Inverse();
	}
}

FAyCreatureRig::FAyCreatureRig()
{
	for (int32 i = 0; i < 4; ++i) for (int32 j = 0; j < 5; ++j) Leg[i][j] = INDEX_NONE;
	for (int32 i = 0; i < 2; ++i) for (int32 j = 0; j < 4; ++j) Wing[i][j] = INDEX_NONE;
	for (int32 i = 0; i < 8; ++i) Fish[i] = INDEX_NONE;
}

FAnimInstanceProxy* UAyCreatureAnimInstance::CreateAnimInstanceProxy()
{
	return new FAyCreatureAnimProxy(this);
}

void UAyCreatureAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void FAyCreatureAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UAyCreatureAnimInstance* Inst = Cast<UAyCreatureAnimInstance>(InAnimInstance))
	{
		In = Inst->PoseInput;
	}
}

void FAyCreatureAnimProxy::Update(float DeltaSeconds)
{
	const UAyCreatureSpecies* Sp = In.Species;
	Dt = FMath::Min(DeltaSeconds, 0.1f);
	Time += Dt;
	if (!Sp)
	{
		return;
	}
	const float ASpd = FMath::Abs(In.Speed);
	switch (In.Body)
	{
	case EAyCreatureBody::Quadruped:
	{
		const float RunStart = Sp->WalkSpeed * 1.5f;
		const float RunFull = FMath::Max(RunStart + 1.f, Sp->RunSpeed * 0.5f);
		RunBlend = FMath::FInterpTo(RunBlend, FMath::SmoothStep(RunStart, RunFull, ASpd), Dt, 4.f);
		const float Stride = FMath::Lerp(Sp->WalkStride, Sp->RunStride, RunBlend) * (1.f + Sp->StrideSpeedGain * FMath::Max(ASpd - Sp->RunSpeed, 0.f) / FMath::Max(Sp->RunSpeed, 1.f));
		float Freq = ASpd / FMath::Max(Stride, 1.f);
		const float TurnFreq = FMath::Abs(In.TurnRate) / 90.f * 0.9f * (1.f - FMath::Clamp(ASpd / 40.f, 0.f, 1.f));
		Freq = FMath::Max(Freq, TurnFreq);
		CycleFreq = Freq;
		GaitPhase = Frac(GaitPhase + Freq * Dt * (In.Speed < 0.f ? -1.f : 1.f));
		const float Wanted = In.Death > 0.f ? 0.f : FMath::Clamp(FMath::Max(ASpd / 25.f, FMath::Abs(In.TurnRate) / 30.f), 0.f, 1.f);
		StepWeight = FMath::FInterpTo(StepWeight, Wanted, Dt, 6.f);
		for (int32 k = 0; k < 4; ++k)
		{
			Ground[k] = bGroundInit ? FMath::FInterpTo(Ground[k], In.FootGround[k], Dt, 12.f) : In.FootGround[k];
		}
		bGroundInit = true;
		break;
	}
	case EAyCreatureBody::Bird:
		FlapPhase = Frac(FlapPhase + Dt * Sp->FlapRate * (0.7f + 0.3f * In.FlapWeight));
		break;
	case EAyCreatureBody::Fish:
		SwimPhase = Frac(SwimPhase + Dt * Sp->SwimWaveRate * (0.35f + 0.65f * FMath::Clamp(ASpd / 60.f, 0.f, 1.f) + 1.6f * In.Dart));
		break;
	}
}

void FAyCreatureAnimProxy::ResolveRig(const FBoneContainer& Bones, FAyCreatureRig& Rig) const
{
	auto Find = [&Bones](const FString& Name) -> int32
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(FName(*Name));
		if (MeshIndex == INDEX_NONE)
		{
			return INDEX_NONE;
		}
		return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex)).GetInt();
	};
	Rig.Root = Find(TEXT("root"));
	Rig.Pelvis = Find(TEXT("pelvis"));
	Rig.Spine[0] = Find(TEXT("spine_01"));
	Rig.Spine[1] = Find(TEXT("spine_02"));
	Rig.Chest = Find(TEXT("chest"));
	Rig.Neck[0] = Find(TEXT("neck_01"));
	Rig.Neck[1] = Find(TEXT("neck_02"));
	Rig.Head = Find(TEXT("head"));
	for (int32 i = 0; i < 4; ++i)
	{
		Rig.Tail[i] = Find(FString::Printf(TEXT("tail_%02d"), i + 1));
		for (int32 j = 0; j < 5; ++j)
		{
			Rig.Leg[i][j] = Find(FString::Printf(TEXT("%s_%s"), LegPrefix[i], LegPart[j]));
		}
	}
	for (int32 s = 0; s < 2; ++s)
	{
		for (int32 j = 0; j < 4; ++j)
		{
			Rig.Wing[s][j] = Find(FString::Printf(TEXT("wing_%s_%s"), WingSide[s], WingPart[j]));
		}
	}
	for (int32 i = 0; i < 8; ++i)
	{
		Rig.Fish[i] = Find(FString::Printf(TEXT("body_%02d"), i));
	}
}

bool FAyCreatureAnimProxy::Evaluate(FPoseContext& Output)
{
	FCompactPose& Pose = Output.Pose;
	Pose.ResetToRefPose();
	const UAyCreatureSpecies* Sp = In.Species;
	if (!Sp)
	{
		return true;
	}
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const int32 Num = Pose.GetNumBones();
	FAyCreatureRig Rig;
	ResolveRig(Bones, Rig);

	TArray<FTransform, TInlineAllocator<64>> RefCS;
	TArray<int32, TInlineAllocator<64>> Parent;
	RefCS.SetNum(Num);
	Parent.SetNum(Num);
	for (const FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
	{
		const int32 i = I.GetInt();
		const FCompactPoseBoneIndex P = Pose.GetParentBoneIndex(I);
		Parent[i] = P.IsValid() ? P.GetInt() : INDEX_NONE;
		RefCS[i] = P.IsValid() ? Pose[I] * RefCS[P.GetInt()] : Pose[I];
	}
	auto Has = [Num](int32 b) { return b >= 0 && b < Num; };
	auto RefPos = [&RefCS](int32 b) { return RefCS[b].GetLocation(); };

	const FVector Up = FVector::UpVector;
	FVector Fwd = FVector::ForwardVector;
	if (In.Body == EAyCreatureBody::Fish)
	{
		if (Has(Rig.Fish[0]) && Has(Rig.Fish[7]))
		{
			Fwd = RefPos(Rig.Fish[0]) - RefPos(Rig.Fish[7]);
		}
	}
	else if (Has(Rig.Pelvis) && Has(Rig.Head))
	{
		Fwd = RefPos(Rig.Head) - RefPos(Rig.Pelvis);
	}
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Right = FVector::CrossProduct(Up, Fwd);

	auto Q = [](const FVector& Axis, float Deg) { return FQuat(Axis, FMath::DegreesToRadians(Deg)); };
	auto Pitch = [&](float Deg) { return Q(Right, -Deg); };
	auto Yaw = [&](float Deg) { return Q(Up, Deg); };
	auto Roll = [&](float Deg) { return Q(Fwd, Deg); };

	TArray<FQuat, TInlineAllocator<64>> Local;
	TArray<FQuat, TInlineAllocator<64>> Delta;
	TArray<FVector, TInlineAllocator<64>> NewPos;
	TArray<bool, TInlineAllocator<64>> bAbsolute;
	Local.Init(FQuat::Identity, Num);
	Delta.Init(FQuat::Identity, Num);
	NewPos.SetNum(Num);
	bAbsolute.Init(false, Num);

	auto AddLocal = [&](int32 b, const FQuat& R) { if (Has(b)) { Local[b] = Local[b] * R; } };

	const float ASpd = FMath::Abs(In.Speed);
	const float Death = FMath::Clamp(In.Death, 0.f, 1.f);
	const float DeathEase = FMath::InterpEaseIn(0.f, 1.f, Death, 2.2f);
	const float Seed = In.Seed;
	const float HitW = In.HitAge < 0.8f ? FMath::Exp(-In.HitAge * 6.f) : 0.f;
	const float Flinch = FMath::Sin(In.HitAge * 22.f) * HitW;

	FTransform BodyX = FTransform::Identity;
	bool bBodyX = false;

	float LegOffset[4] = { 0.f, 0.f, 0.f, 0.f };
	float Duty = 0.65f;
	float StrideNow = 0.f;
	float Lift = 0.f;
	float Gallopness = 0.f;

	if (In.Body == EAyCreatureBody::Quadruped && Has(Rig.Pelvis))
	{
		const float Stride = FMath::Lerp(Sp->WalkStride, Sp->RunStride, RunBlend);
		Gallopness = Sp->RunGait == EAyRunGait::Trot ? 0.f : RunBlend;
		Duty = FMath::Lerp(0.66f, Sp->RunGait == EAyRunGait::Trot ? 0.5f : 0.38f, RunBlend);
		Lift = FMath::Lerp(Sp->FootLift.X, Sp->FootLift.Y, RunBlend) * StepWeight;
		StrideNow = FMath::Min(Stride * 1.2f, CycleFreq > 0.01f ? ASpd * Duty / CycleFreq : 0.f) * StepWeight;
		const float* RunOffsets = Sp->RunGait == EAyRunGait::Trot ? TrotOffsets : (Sp->RunGait == EAyRunGait::Bound ? BoundOffsets : GallopOffsets);
		for (int32 k = 0; k < 4; ++k)
		{
			LegOffset[k] = LerpPhase(WalkOffsets[k], RunOffsets[k], RunBlend);
		}

		FVector EndRef[4];
		bool bLegs = true;
		for (int32 k = 0; k < 4; ++k)
		{
			bLegs &= Has(Rig.Leg[k][4]);
			EndRef[k] = bLegs ? RefPos(Rig.Leg[k][4]) : FVector::ZeroVector;
		}
		float SlopePitch = 0.f, SlopeRoll = 0.f, GroundZ = 0.f;
		if (bLegs)
		{
			const float GF = 0.5f * (Ground[0] + Ground[1]);
			const float GH = 0.5f * (Ground[2] + Ground[3]);
			const float GL = 0.5f * (Ground[0] + Ground[2]);
			const float GR = 0.5f * (Ground[1] + Ground[3]);
			const float Span = FMath::Max(FVector::DotProduct(EndRef[0] + EndRef[1] - EndRef[2] - EndRef[3], Fwd) * 0.5f, 10.f);
			const float Width = FMath::Max(FVector::DotProduct(EndRef[1] + EndRef[3] - EndRef[0] - EndRef[2], Right) * 0.5f, 5.f);
			SlopePitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(GF - GH, Span)), -35.f, 35.f);
			SlopeRoll = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(GR - GL, Width * 2.f)), -20.f, 20.f);
			const float Spread = FMath::Max(FMath::Max(Ground[0], Ground[1]), FMath::Max(Ground[2], Ground[3])) - FMath::Min(FMath::Min(Ground[0], Ground[1]), FMath::Min(Ground[2], Ground[3]));
			GroundZ = 0.25f * (Ground[0] + Ground[1] + Ground[2] + Ground[3]) - 0.15f * Spread;
		}
		const float Phase2Pi = GaitPhase * 2.f * UE_PI;
		const float BobAmp = FMath::Lerp(Sp->BodyBob.X, Sp->BodyBob.Y, RunBlend) * StepWeight;
		const float Bob = FMath::Lerp(0.5f * BobAmp * FMath::Sin(2.f * Phase2Pi), 0.5f * BobAmp * FMath::Sin(Phase2Pi - 0.5f * UE_PI), Gallopness);
		const float GallopPitch = Gallopness * StepWeight * 5.f * FMath::Sin(Phase2Pi);
		const float Lean = FMath::Clamp(-In.TurnRate * ASpd * 0.00012f, -12.f, 12.f);
		const float AttackLunge = In.Attack;

		const FQuat BodyRot = Roll(SlopeRoll * 0.6f + Lean + Flinch * 4.f) * Pitch(SlopePitch * 0.85f + GallopPitch - AttackLunge * 6.f);
		const FVector Pivot = Has(Rig.Chest) ? 0.5f * (RefPos(Rig.Pelvis) + RefPos(Rig.Chest)) : RefPos(Rig.Pelvis);
		BodyX = FTransform(-Pivot) * FTransform(BodyRot) * FTransform(Pivot + Up * (GroundZ + Bob) - Fwd * (Flinch * 5.f - AttackLunge * 10.f));
		if (In.StandUp > 0.f && Has(Rig.Leg[2][0]) && Has(Rig.Leg[3][0]))
		{
			const FVector Hip = 0.5f * (RefPos(Rig.Leg[2][0]) + RefPos(Rig.Leg[3][0]));
			BodyX = FTransform(-Hip) * FTransform(Pitch(68.f * In.StandUp)) * FTransform(Hip) * BodyX;
		}
		bBodyX = true;

		const float Bend = FMath::Clamp(In.TurnRate * 0.12f, -18.f, 18.f) * (1.f - Death);
		const float Flex = Gallopness * StepWeight * 7.f * FMath::Sin(Phase2Pi + 0.5f * UE_PI);
		const float Breath = 0.6f * FMath::Sin(Time * 1.4f + Seed * 7.f);
		AddLocal(Rig.Spine[0], Yaw(Bend / 3.f) * Pitch(Flex * 0.5f + Breath * 0.3f));
		AddLocal(Rig.Spine[1], Yaw(Bend / 3.f) * Pitch(Flex * 0.5f));
		AddLocal(Rig.Chest, Yaw(Bend / 3.f) * Pitch(-Flex * 0.3f));

		const float Nod = Sp->HeadNod * StepWeight * (1.f - RunBlend) * FMath::Sin(2.f * Phase2Pi + 1.f);
		const float Counter = -0.6f * (SlopePitch * 0.85f + GallopPitch) - 62.f * In.StandUp;
		const float LookY = FMath::Clamp(In.LookYaw, -110.f, 110.f) * In.LookWeight * (1.f - Death);
		const float LookP = FMath::Clamp(In.LookPitch, -40.f, 40.f) * In.LookWeight * (1.f - Death);
		const float NeckP = In.Graze * Sp->GrazeNeckPitch + In.Alert * 14.f + Counter - In.Attack * 22.f - Death * 10.f;
		const float HeadP = In.Graze * Sp->GrazeHeadPitch - In.Alert * 4.f - Flinch * 10.f;
		const bool bTwoNecks = Has(Rig.Neck[1]);
		const float N0 = bTwoNecks ? 0.55f : 1.f;
		AddLocal(Rig.Neck[0], Yaw(LookY * (bTwoNecks ? 0.35f : 0.7f) + Bend * 0.5f + Death * In.DeathSide * 25.f) * Pitch(NeckP * N0 + Nod * 0.5f + LookP * 0.3f));
		AddLocal(Rig.Neck[1], Yaw(LookY * 0.35f) * Pitch(NeckP * 0.45f + LookP * 0.3f));
		AddLocal(Rig.Head, Yaw(LookY * 0.3f) * Pitch(HeadP + Nod * 0.5f + LookP * 0.4f));

		int32 TailCount = 0;
		for (int32 t = 0; t < 4; ++t) { TailCount += Has(Rig.Tail[t]) ? 1 : 0; }
		for (int32 t = 0; t < 4; ++t)
		{
			if (!Has(Rig.Tail[t]))
			{
				continue;
			}
			const float W = float(t + 1) / FMath::Max(TailCount, 1);
			const float Sway = Sp->TailSway * (0.6f * FMath::Sin(Time * 1.9f + Seed * 5.f + t * 0.7f) + 0.4f * FMath::Sin(Time * 0.7f + t)) * W * (1.f - Death * 0.8f);
			const float Raise = (t == 0 ? 1.f : 0.3f) * RunBlend * StepWeight * Sp->TailSway * 0.8f + (t == 0 ? In.Alert * 6.f : 0.f);
			AddLocal(Rig.Tail[t], Yaw(Sway - Bend * 0.6f / FMath::Max(TailCount, 1)) * Pitch(Raise));
		}
	}
	else if (In.Body == EAyCreatureBody::Bird && Has(Rig.Pelvis))
	{
		const float FlapW = FMath::Clamp(In.FlapWeight, 0.f, 1.f) * (1.f - Death);
		const float Fp = FlapPhase * 2.f * UE_PI;
		const float Up1 = Sp->FlapAmplitude * FlapW * FMath::Sin(Fp);
		const float Dihedral = 5.f + (1.f - FlapW) * 2.f * FMath::Sin(Time * 0.9f + Seed * 3.f) - Death * 40.f;
		for (int32 s = 0; s < 2; ++s)
		{
			const float Sign = s == 0 ? -1.f : 1.f;
			const float Gust = (1.f - FlapW) * 1.5f * FMath::Sin(Time * 3.1f + s * 1.7f + Seed);
			const float Fold = FlapW * 14.f * FMath::Max(0.f, -FMath::Cos(Fp));
			AddLocal(Rig.Wing[s][0], Roll(Sign * (Dihedral + Up1)) * Yaw(Sign * Fold * 0.3f));
			AddLocal(Rig.Wing[s][1], Roll(Sign * (Sp->FlapAmplitude * 0.35f * FlapW * FMath::Sin(Fp - 0.7f))) * Yaw(Sign * Fold * 0.6f));
			AddLocal(Rig.Wing[s][2], Roll(Sign * (Sp->FlapAmplitude * 0.3f * FlapW * FMath::Sin(Fp - 1.3f) + Gust)) * Yaw(Sign * Fold));
		}
		const FVector Pivot = RefPos(Rig.Pelvis);
		const float Heave = -FlapW * 3.f * FMath::Sin(Fp);
		BodyX = FTransform(-Pivot) * FTransform(Pitch(FlapW * 2.f * FMath::Sin(Fp + UE_PI))) * FTransform(Pivot + Up * Heave);
		bBodyX = true;
		for (int32 t = 0; t < 4; ++t)
		{
			AddLocal(Rig.Tail[t], Yaw(-In.TurnRate * 0.08f) * Pitch(-In.Climb * 0.3f + FlapW * 3.f * FMath::Sin(Fp)));
		}
		AddLocal(Rig.Neck[0], Yaw(FMath::Clamp(In.LookYaw, -60.f, 60.f) * In.LookWeight * 0.5f) * Pitch(-Heave * 0.5f));
		AddLocal(Rig.Head, Yaw(FMath::Clamp(In.LookYaw, -60.f, 60.f) * In.LookWeight * 0.5f) * Pitch(-In.Climb * 0.2f));
	}
	else if (In.Body == EAyCreatureBody::Fish)
	{
		int32 Count = 0;
		for (int32 i = 0; i < 8; ++i) { Count += Has(Rig.Fish[i]) ? 1 : 0; }
		const float Sp2Pi = SwimPhase * 2.f * UE_PI;
		const float Live = 1.f - Death;
		float First = 0.f;
		for (int32 i = 1; i < 8; ++i)
		{
			if (!Has(Rig.Fish[i]))
			{
				continue;
			}
			const float U = float(i) / FMath::Max(Count - 1, 1);
			const float Amp = Sp->SwimWaveAmplitude * (0.2f + 0.8f * FMath::Pow(U, 1.4f)) * 2.2f / FMath::Max(Count, 1) * (1.f + In.Dart * 0.6f);
			const float Angle = Live * (Amp * FMath::Sin(Sp2Pi - i * 0.75f) + In.TurnRate * 0.06f / FMath::Max(Count, 1));
			if (i == 1)
			{
				First = Angle;
			}
			AddLocal(Rig.Fish[i], Yaw(Angle));
		}
		AddLocal(Rig.Fish[0], Yaw(-0.4f * First));
	}

	TArray<FQuat, TInlineAllocator<64>> NewRot;
	NewRot.SetNum(Num);
	auto SolveLeg = [&](int32 k, const FVector& Hip, const FQuat& ParentDelta)
	{
		const int32* B = Rig.Leg[k];
		const FVector J0 = RefPos(B[0]), J1 = RefPos(B[1]), J2 = RefPos(B[2]), E = RefPos(B[4]);
		const FVector J3 = Has(B[3]) ? RefPos(B[3]) : E;
		float W = 1.f - Death;
		if (k < 2)
		{
			W *= 1.f - In.StandUp;
		}

		const float T = Frac(GaitPhase + LegOffset[k]);
		float X = 0.f, LiftNow = 0.f, SwingFlex = 0.f;
		if (T < Duty)
		{
			X = StrideNow * (0.5f - T / Duty);
		}
		else
		{
			const float S = (T - Duty) / FMath::Max(1.f - Duty, 0.05f);
			X = StrideNow * (-0.5f + FMath::SmoothStep(0.f, 1.f, S));
			LiftNow = Lift * FMath::Sin(UE_PI * S);
			SwingFlex = 0.35f * StepWeight * FMath::Sin(UE_PI * S);
		}
		FVector P = E + Fwd * X;
		P.Z = E.Z + Ground[k] + LiftNow;

		const FQuat InvBody = ParentDelta.Inverse();
		const FVector Tgt = InvBody.RotateVector(P - Hip);
		auto To2D = [&](const FVector& V) { return FVector2D(FVector::DotProduct(V, Fwd), FVector::DotProduct(V, Up)); };
		const FVector2D Seg[4] = { To2D(J1 - J0), To2D(J2 - J1), To2D(J3 - J2), To2D(E - J3) };
		const float Gain = Sp->FootFlex / 55.f;
		const float Joint[3] = { (k < 2 ? 25.f : -35.f) * Gain, (k < 2 ? -95.f : 60.f) * Gain, (k < 2 ? -35.f : -30.f) * Gain };
		auto Rot2 = [](const FVector2D& V, float Deg)
		{
			const float R = FMath::DegreesToRadians(Deg), C = FMath::Cos(R), S2 = FMath::Sin(R);
			return FVector2D(V.X * C - V.Y * S2, V.X * S2 + V.Y * C);
		};
		auto Reach = [&](float F)
		{
			FVector2D V = Seg[0];
			float Acc = 0.f;
			for (int32 j = 1; j < 4; ++j)
			{
				Acc += Joint[j - 1] * F;
				V += Rot2(Seg[j], Acc);
			}
			return V;
		};
		const FVector2D T2 = To2D(Tgt);
		const float Want = T2.Size();
		float F = SwingFlex;
		if (Reach(F).Size() > Want)
		{
			float Lo = F, Hi = 1.3f;
			for (int32 It = 0; It < 10; ++It)
			{
				const float Mid = 0.5f * (Lo + Hi);
				(Reach(Mid).Size() > Want ? Lo : Hi) = Mid;
			}
			F = Hi;
		}
		const FVector2D V = Reach(F);
		const float Swing = FMath::RadiansToDegrees(FMath::Atan2(T2.Y, T2.X) - FMath::Atan2(V.Y, V.X));
		auto Blend = [&](const FQuat& R) { return FQuat::Slerp(ParentDelta, ParentDelta * R, W).GetNormalized(); };
		float Acc = FMath::UnwindDegrees(Swing);
		for (int32 j = 0; j < 4; ++j)
		{
			if (j > 0)
			{
				Acc += Joint[j - 1] * F;
			}
			const int32 Bone = B[j];
			if (Has(Bone))
			{
				Delta[Bone] = Blend(Q(Right, -Acc));
				bAbsolute[Bone] = j > 0;
			}
		}
		if (Has(B[4]))
		{
			Delta[B[4]] = Has(B[3]) ? Delta[B[3]] : Delta[B[2]];
			bAbsolute[B[4]] = true;
		}
	};

	for (const FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
	{
		const int32 i = I.GetInt();
		const int32 p = Parent[i];
		if (p == INDEX_NONE)
		{
			NewPos[i] = RefPos(i);
			Delta[i] = Local[i];
		}
		else
		{
			NewPos[i] = NewPos[p] + Delta[p].RotateVector(RefPos(i) - RefPos(p));
			if (!bAbsolute[i])
			{
				Delta[i] = Delta[p] * Local[i];
			}
		}
		if (i == Rig.Pelvis && bBodyX)
		{
			NewPos[i] = BodyX.TransformPosition(RefPos(i));
			Delta[i] = BodyX.GetRotation() * Local[i];
		}
		if (In.Body == EAyCreatureBody::Quadruped)
		{
			for (int32 k = 0; k < 4; ++k)
			{
				if (i == Rig.Leg[k][0] && Has(Rig.Leg[k][1]) && Has(Rig.Leg[k][2]) && Has(Rig.Leg[k][4]) && p != INDEX_NONE)
				{
					SolveLeg(k, NewPos[i], Delta[p]);
				}
			}
		}
		NewRot[i] = (Delta[i] * RefCS[i].GetRotation()).GetNormalized();
	}

	if (Death > 0.f && In.Body != EAyCreatureBody::Bird)
	{
		const FVector Center = Has(Rig.Pelvis) && Has(Rig.Chest) ? 0.5f * (NewPos[Rig.Pelvis] + NewPos[Rig.Chest]) : (Has(Rig.Fish[3]) ? NewPos[Rig.Fish[3]] : FVector::ZeroVector);
		FTransform G;
		if (In.Body == EAyCreatureBody::Fish)
		{
			G = FTransform(-Center) * FTransform(Roll(180.f * DeathEase)) * FTransform(Center);
		}
		else
		{
			const float Side = In.DeathSide >= 0.f ? 1.f : -1.f;
			FVector Pivot = Center + Right * Side * Sp->BodyRadius * 0.9f;
			Pivot.Z = 0.25f * (Ground[0] + Ground[1] + Ground[2] + Ground[3]);
			G = FTransform(-Pivot) * FTransform(Roll(-Side * 86.f * DeathEase)) * FTransform(Pivot);
		}
		for (int32 i = 0; i < Num; ++i)
		{
			NewPos[i] = G.TransformPosition(NewPos[i]);
			NewRot[i] = (G.GetRotation() * NewRot[i]).GetNormalized();
		}
	}

	for (const FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
	{
		const int32 i = I.GetInt();
		const int32 p = Parent[i];
		FTransform& Out = Pose[I];
		if (p == INDEX_NONE)
		{
			Out.SetRotation(NewRot[i]);
			Out.SetTranslation(NewPos[i]);
		}
		else
		{
			const FQuat InvParent = NewRot[p].Inverse();
			Out.SetRotation((InvParent * NewRot[i]).GetNormalized());
			Out.SetTranslation(InvParent.RotateVector(NewPos[i] - NewPos[p]));
		}
	}
	return true;
}
