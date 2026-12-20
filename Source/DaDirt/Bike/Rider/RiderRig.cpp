// RiderRig.cpp — the stand-in bike for the rider benches. Engine-free.

#include "Bike/Rider/RiderRig.h"

#include "Bike/Common/BikeCommon.h"

#include <cmath>

namespace DaBike::Rider
{
	FPadState PadFor(const FRiderIntent& Intent)
	{
		FPadState P;
		P.LeftX = -Intent.Steer;
		P.LeftY = Intent.BarPush;
		P.RightY = Intent.HipForeAft;
		P.RightX = -Intent.Lean;
		P.RightTrigger = Intent.Throttle;
		P.LeftTrigger = Intent.FrontBrake;
		P.Buttons = (Intent.bBrace ? EPad::Y : 0u) | (Intent.RearBrake > 0.5 ? EPad::LB : 0u) | (Intent.Clutch > 0.5 ? EPad::RB : 0u);
		return P;
	}

	FRiderRig::FRiderRig(ERigMotion InMotion, const FRiderSpec& Spec) : Rider(Spec), Motion(InMotion)
	{
		FBodyDef Bike;
		Bike.Name = "bike (rig)";
		Bike.Parent = -1;
		Bike.Joint = Motion == ERigMotion::Free ? EJointType::Free : EJointType::Prescribed;
		Bike.Mass = BikeSpec.MassKg;
		Bike.Com = BikeSpec.Com;
		Bike.InertiaCom = FMat3::Diagonal(BikeSpec.Inertia.X, BikeSpec.Inertia.Y, BikeSpec.Inertia.Z);
		MB.Bodies.push_back(Bike);
		const int First = MB.Append(Rider.Model.Body.Bodies);
		MB.Finalize();
		S.Init(MB);
		Kin.Init(MB);
		Work.Init(MB);

		FBikeLink Link;
		Link.FrameBody = 0;
		Link.SteeringBody = 0;   // steering locked to the frame on the rig
		Link.SteeringFrameInBody = Rider.Contacts.Touch.SteeringToFrame();
		Link.SteeringOriginInBody = Rider.Contacts.Touch.TopClampInFrame;
		Rider.Attach(First, Link);
		BasePos = { 0.0, 0.0, -Rider.Contacts.Touch.GroundZ };   // ground at world z = 0
		S.RootPos[0] = BasePos;
	}

	void FRiderRig::PrepareStage(double T, FMultibodyState& Stage)
	{
		if (Motion == ERigMotion::Free)
		{
			return;
		}
		const double Tn = Time + T;
		double Z = 0.0, V = 0.0, A = 0.0;
		if (Motion == ERigMotion::Heave)
		{
			const double W = 2.0 * DaBike::KPi * HeaveHz;
			Z = HeaveAmpM * std::sin(W * Tn);
			V = HeaveAmpM * W * std::cos(W * Tn);
			A = -HeaveAmpM * W * W * std::sin(W * Tn);
		}
		Stage.RootPos[0] = BasePos + FVec3{ 0, 0, Z };
		Stage.Rot[0] = FQuatD::Identity();
		Stage.RootVel[0] = FSVec{ {}, { 0, 0, V } };
		Stage.RootAcc[0] = FSVec{ {}, { 0, 0, A } };
	}

	void FRiderRig::Forces(double, double Weight, const FMultibodyState& Stage, const FMultibodyScratch& StageKin,
		std::vector<double>& Tau, std::vector<FSVec>& Fext)
	{
		Rider.StageForces(MB, Stage, StageKin, Weight, Tau, Fext);
	}

	void FRiderRig::Place(const FRiderIntent& Intent)
	{
		Time = 0.0;
		PrepareStage(0.0, S);
		Rider.PlaceOnBike(MB, S, Kin, Intent, Gravity);
	}

	void FRiderRig::Step(const FPadState& Pad)
	{
		IntegrateRK4(MB, S, Work, Dt, Gravity, *this);
		Time += Dt;
		ForwardKinematics(MB, S, Kin);
		Rider.EndSubstep(MB, S, Kin, Pad, Gravity, Dt);
	}

	void FRiderRig::AxleLoads(double& Front, double& Rear) const
	{
		// Moments about the rear contact patch (y axis): M = rz Fx - rx Fz, the front
		// normal force contributing -WB N_f. Horizontal ground forces act at the ground
		// line and have no moment about it.
		const FBikeTouchSpec& T = Rider.Contacts.Touch;
		const FBodyKinematics& FK = Kin.Kin[0];
		const FVec3 Rc{ T.RearContactX, 0.0, T.GroundZ };
		const double WB = T.FrontContactX - T.RearContactX;
		double Moment = 0.0;
		double Vertical = 0.0;
		const auto Add = [&](const FVec3& FWorld, const FVec3& PWorld)
		{
			const FVec3 F = FK.Rot.Transposed() * FWorld;
			const FVec3 R = FK.Rot.Transposed() * (PWorld - FK.Pos) - Rc;
			Moment += R.Z * F.X - R.X * F.Z;
			Vertical += -F.Z;
		};
		Add(Gravity * BikeSpec.MassKg, WorldPoint(FK, BikeSpec.Com));
		const FContactReport& Rep = Rider.ContactReport;
		for (int C = 0; C < KNumContacts; ++C)
		{
			if (Rep.Weight[C] > 0.0)
			{
				Add(-Rep.ForceOnRider[C], Rep.Point[C] / Rep.Weight[C]);
			}
		}
		Front = Moment / WB;
		Rear = Vertical - Front;
	}
}
