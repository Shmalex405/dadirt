// RiderSystem.cpp — wiring of body, contacts, muscles and brain. Engine-free.

#include "Bike/Rider/RiderSystem.h"

namespace DaBike::Rider
{
	FRiderSystem::FRiderSystem(const FRiderSpec& Spec)
	{
		Model = BuildRider(Spec);
	}

	void FRiderSystem::Attach(int InRiderFirst, const FBikeLink& InLink, double StepS)
	{
		RiderFirst = InRiderFirst;
		Link = InLink;
		Muscles.Tuning.StepS = StepS;
	}

	void FRiderSystem::PlaceOnBike(const FMultibody& MB, FMultibodyState& S, FMultibodyScratch& Kin, const FRiderIntent& Intent,
		const FVec3& Gravity)
	{
		ForwardKinematics(MB, S, Kin);
		FBrainInput In;
		In.Model = &Model;
		In.Contacts = &Contacts;
		In.Link = &Link;
		In.MB = &MB;
		In.Kin = &Kin;
		In.RiderFirst = RiderFirst;
		In.Gravity = Gravity;
		Brain.PlanStatic(Intent, In, Plan);
		const FRiderBrain::FPoseFrame& Pose = Brain.LastPose();

		// Rider segments from the planned pose (frame coords) into the multibody state.
		const FBodyKinematics& FK = Kin.Kin[Link.FrameBody];
		const FQuatD FrameRot = FQuatD::FromMatrix(FK.Rot);
		const int Root = RiderFirst;
		S.RootPos[Root] = FK.Pos + FK.Rot * Pose.Pos[0];
		S.Rot[Root] = FrameRot * Pose.Rot[0];
		for (int I = 1; I < KNumSeg; ++I)
		{
			const int Par = Model.Body.Bodies[I].Parent;
			const FQuatD Joint = Pose.Rot[Par].Conjugate() * Pose.Rot[I];
			if (Model.Joints[I].NumAxes == 1)
			{
				S.Coord[Root + I] = Plan.Joints.Target[I][0] / Model.Joints[I].Axis[0].Sign;
			}
			else
			{
				S.Rot[Root + I] = Joint.Normalized();
			}
		}
		// At rest relative to the frame: the pelvis moves with the frame body, joints still.
		const FVec3 WWorld = FK.Rot * FK.Vel.A;
		const FMat3 PelvisRt = S.Rot[Root].ToMatrix().Transposed();
		const FVec3 PelvisLocalInFrame = FK.Rot.Transposed() * (S.RootPos[Root] - FK.Pos);
		const FVec3 VWorld = WorldPointVelocity(FK, PelvisLocalInFrame);
		const int Off = MB.DofOffset(Root);
		const FVec3 Wb = PelvisRt * WWorld;
		const FVec3 Vb = PelvisRt * VWorld;
		S.Qd[Off + 0] = Wb.X; S.Qd[Off + 1] = Wb.Y; S.Qd[Off + 2] = Wb.Z;
		S.Qd[Off + 3] = Vb.X; S.Qd[Off + 4] = Vb.Y; S.Qd[Off + 5] = Vb.Z;
		for (int I = 1; I < KNumSeg; ++I)
		{
			const int O = MB.DofOffset(Root + I);
			for (int K = 0; K < MB.DofCount(Root + I); ++K)
			{
				S.Qd[O + K] = 0.0;
			}
		}
		ForwardKinematics(MB, S, Kin);

		// Muscles start at the planned effort; contacts grab where they are.
		Muscles.State = FMuscleState{};
		Muscles.State.Activation = Plan.Joints.Activation;
		Contacts.State = FContactState{};
		Contacts.EndSubstep(Model, RiderFirst, Link, Kin, Plan.Drive);
	}

	void FRiderSystem::StageForces(const FMultibody& MB, const FMultibodyState& S, const FMultibodyScratch& Kin, double Weight,
		std::vector<double>& Tau, std::vector<FSVec>& Fext)
	{
		Muscles.Torques(Model, RiderFirst, MB, S, Plan.Joints, Weight, Tau, &StageMuscleReport);
		Contacts.Forces(Model, RiderFirst, Link, Kin, Plan.Drive, Weight, Fext, &StageContactReport);
	}

	void FRiderSystem::EndSubstep(const FMultibody& MB, const FMultibodyState& S, const FMultibodyScratch& Kin, const FPadState& Pad,
		const FVec3& Gravity, double Dt)
	{
		ContactReport = StageContactReport;
		MuscleReport = StageMuscleReport;
		StageContactReport.Clear();
		StageMuscleReport.Clear();

		Contacts.EndSubstep(Model, RiderFirst, Link, Kin, Plan.Drive);
		Muscles.EndSubstep(Model, RiderFirst, MB, S, Plan.Joints, Dt);

		FBrainInput In;
		In.Model = &Model;
		In.Contacts = &Contacts;
		In.Link = &Link;
		In.MB = &MB;
		In.Kin = &Kin;
		In.RiderFirst = RiderFirst;
		In.Gravity = Gravity;
		In.Dt = Dt;
		In.ThrottleTwistRad = ContactReport.ThrottleTwistRad;
		Brain.Step(Pad, In, Plan);
	}

	FRiderLoads FRiderSystem::Loads(const FMultibody& MB, const FMultibodyScratch& Kin) const
	{
		FRiderLoads L;
		const FContactReport& R = ContactReport;
		const auto On = [&](EContact C) { return -R.ForceOnRider[static_cast<int>(C)]; };
		L.Peg[0] = On(EContact::PegL);
		L.Peg[1] = On(EContact::PegR);
		L.Grip[0] = On(EContact::GripL);
		L.Grip[1] = On(EContact::GripR);
		L.Seat = On(EContact::SeatL) + On(EContact::SeatR);
		L.Knee[0] = On(EContact::KneeL);
		L.Knee[1] = On(EContact::KneeR);
		L.Total = L.Peg[0] + L.Peg[1] + L.Grip[0] + L.Grip[1] + L.Seat + L.Knee[0] + L.Knee[1];
		const FBodyKinematics& FK = Kin.Kin[Link.FrameBody];
		const FMomentum M = ComputeMomentum(MB, Kin, { 0, 0, 0 }, RiderFirst, RiderFirst + KNumSeg);
		L.ComFrame = FK.Rot.Transposed() * (M.Com - FK.Pos);
		const FMat3 IWorld = CompositeInertiaWorld(MB, Kin, M.Com, RiderFirst, RiderFirst + KNumSeg);
		L.InertiaCom = FK.Rot.Transposed() * IWorld * FK.Rot;
		return L;
	}
}
