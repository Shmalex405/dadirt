// RiderBodyBench.cpp — the built body against what living people measure.

#include "Bike/Common/BikeCommon.h"
#include "Bike/Rider/RiderBody.h"

#include <cmath>

namespace DaBike::Rider::BodyBench
{
	/** The body standing in the reference pose, boot soles on z = 0. */
	struct FStanding
	{
		FRiderModel Model;
		FMultibodyState State;
		FMultibodyScratch Scratch;

		explicit FStanding(const FRiderSpec& Spec)
		{
			Model = BuildRider(Spec);
			State.Init(Model.Body);
			Scratch.Init(Model.Body);
			State.RootPos[0] = { 0, 0, Model.HipHeightM };
			ForwardKinematics(Model.Body, State, Scratch);
		}
	};
}

DABIKE_BENCH(RiderBody, "riderbody", "rider body: segment masses, CoM and inertia against measured people")
{
	using namespace DaBike::Rider;
	using namespace DaBike::Rider::BodyBench;
	const FRiderSpec Spec;
	FStanding S(Spec);
	const FRiderModel& M = S.Model;

	B.Section("the reference rider");
	B.Printf("  stature %.3f m, nude mass %.1f kg, gear %.2f kg, all-up %.2f kg", Spec.StatureM, M.BodyMassKg, M.GearMassKg, M.TotalMassKg);
	B.Printf("  %-12s %8s %8s %8s %8s %9s %9s %9s", "segment", "mass kg", "len m", "com x", "com z", "Ixx", "Iyy", "Izz");
	for (int I = 0; I < KNumSeg; ++I)
	{
		const FBodyDef& D = M.Body.Bodies[I];
		B.Printf("  %-12s %8.3f %8.3f %8.3f %8.3f %9.5f %9.5f %9.5f", D.Name, D.Mass, M.SegLengthM[I], D.Com.X, D.Com.Z,
			D.InertiaCom.M[0][0], D.InertiaCom.M[1][1], D.InertiaCom.M[2][2]);
	}

	double PctSum = 0.0;
	for (int R = 0; R < 10; ++R)
	{
		const double Paired = (R >= 4) ? 2.0 : 1.0;
		PctSum += DeLevaMale()[R].MassPct * Paired;
	}
	B.Check("de Leva segment masses sum", PctSum, 99.99, 100.01, "%", "de Leva 1996 Table 4 (head, 3 trunk, 2 x 6 limb)");
	B.Check("nude mass rebuilt", M.BodyMassKg, Spec.BodyMassKg - 1e-9, Spec.BodyMassKg + 1e-9, "kg", "segments sum to the body");

	B.Section("standing, reference pose (barefoot) - whole-body centre of mass and inertia");
	{
		FRiderSpec Bare = Spec;
		Bare.Gear.clear();
		Bare.Gear.push_back({ "none", ESeg::Pelvis, 0.0, {}, {}, "" });
		Bare.BootSoleM = 0.0;
		FStanding N(Bare);
		const FMomentum Mo = ComputeMomentum(N.Model.Body, N.Scratch, { 0, 0, -DaBike::KGravity });
		const FMat3 I = CompositeInertiaWorld(N.Model.Body, N.Scratch, Mo.Com);
		const double H = Bare.StatureM;
		B.Printf("  CoM height %.3f m = %.4f of stature", Mo.Com.Z, Mo.Com.Z / H);
		B.Printf("  inertia about the CoM: Ixx (roll, AP axis) %.2f  Iyy (pitch, ML axis) %.2f  Izz (yaw) %.3f kg m^2",
			I.M[0][0], I.M[1][1], I.M[2][2]);
		B.Check("standing CoM height / stature", Mo.Com.Z / H, 0.54, 0.58, "", "[typical, confirm] adult males 0.55-0.57");
	}

	B.Section("anatomical angles round trip (every ball joint, a posture near each range's middle)");
	{
		FMultibodyState St = S.State;
		double WorstDeg = 0.0;
		for (int I = 1; I < KNumSeg; ++I)
		{
			const FJointSpec& J = M.Joints[I];
			if (J.NumAxes != 3)
			{
				continue;
			}
			double Want[3];
			for (int A = 0; A < 3; ++A)
			{
				Want[A] = 0.3 * J.Axis[A].RomLoRad + 0.5 * J.Axis[A].RomHiRad;
			}
			St.Rot[I] = JointRotationFromAnatomical(M, static_cast<ESeg>(I), Want);
			double Got[3];
			AnatomicalAngles(M, St, static_cast<ESeg>(I), Got);
			for (int A = 0; A < 3; ++A)
			{
				WorstDeg = std::fmax(WorstDeg, std::fabs(Got[A] - Want[A]) / DaBike::KDegToRad);
			}
		}
		B.Check("worst round-trip error", WorstDeg, 0.0, 1e-9, "deg", "Euler YXZ decomposition is exact away from gimbal lock");
	}

	B.Section("sign conventions: each named motion moves the limb the way anatomy says");
	{
		FMultibodyState St = S.State;
		FMultibodyScratch Sc = S.Scratch;
		const auto Seg = [&](ESeg E) { return Idx(E); };
		const auto DistalWorld = [&](ESeg E, const FVec3& Local) { ForwardKinematics(M.Body, St, Sc); return WorldPoint(Sc.Kin[Seg(E)], Local); };
		const double A30[3] = { 30.0 * DaBike::KDegToRad, 0, 0 };
		const double Ab[3] = { 0, 30.0 * DaBike::KDegToRad, 0 };
		// Hip flexion brings the left knee forward (+x); abduction takes it out (+y on the left).
		St.Rot[Seg(ESeg::ThighL)] = JointRotationFromAnatomical(M, ESeg::ThighL, A30);
		const FVec3 KneeFlex = DistalWorld(ESeg::ThighL, { 0, 0, -0.4 });
		St.Rot[Seg(ESeg::ThighL)] = JointRotationFromAnatomical(M, ESeg::ThighL, Ab);
		const FVec3 KneeAbd = DistalWorld(ESeg::ThighL, { 0, 0, -0.4 });
		St.Rot[Seg(ESeg::ThighR)] = JointRotationFromAnatomical(M, ESeg::ThighR, Ab);
		const FVec3 KneeAbdR = DistalWorld(ESeg::ThighR, { 0, 0, -0.4 });
		St.Rot[Seg(ESeg::ThighL)] = FQuatD::Identity();
		St.Rot[Seg(ESeg::ThighR)] = FQuatD::Identity();
		// Knee flexion takes the foot back (-x).
		St.Coord[Seg(ESeg::ShankL)] = 0.5;
		const FVec3 AnkleKnee = DistalWorld(ESeg::ShankL, { 0, 0, -0.4 });
		St.Coord[Seg(ESeg::ShankL)] = 0.0;
		// Elbow flexion brings the hand forward (+x).
		St.Coord[Seg(ESeg::ForearmR)] = 0.5;
		const FVec3 HandElbow = DistalWorld(ESeg::ForearmR, { 0, 0, -0.25 });
		St.Coord[Seg(ESeg::ForearmR)] = 0.0;
		// Ankle dorsiflexion lifts the toe (+z).
		St.Rot[Seg(ESeg::FootL)] = JointRotationFromAnatomical(M, ESeg::FootL, A30);
		const FVec3 Toe = DistalWorld(ESeg::FootL, { 0.2, 0, 0 });
		St.Rot[Seg(ESeg::FootL)] = FQuatD::Identity();
		// Trunk flexion leans the thorax forward (+x).
		St.Rot[Seg(ESeg::Thorax)] = JointRotationFromAnatomical(M, ESeg::Thorax, A30);
		const FVec3 Neck = DistalWorld(ESeg::Thorax, { 0, 0, 0.2 });
		St.Rot[Seg(ESeg::Thorax)] = FQuatD::Identity();
		const FVec3 Neck0 = DistalWorld(ESeg::Thorax, { 0, 0, 0.2 });
		ForwardKinematics(M.Body, St, Sc);
		const FVec3 Hip0 = WorldPoint(Sc.Kin[Seg(ESeg::ThighL)], {});
		B.Check("hip flexion moves the knee forward", KneeFlex.X, 0.1, 1.0, "m", "anatomy");
		B.Check("left hip abduction moves the knee left", KneeAbd.Y - Hip0.Y, 0.1, 1.0, "m", "anatomy");
		B.Check("right hip abduction moves the knee right", KneeAbdR.Y, -1.0, -0.1, "m", "anatomy");
		B.Check("knee flexion moves the ankle back", AnkleKnee.X, -1.0, -0.1, "m", "anatomy");
		B.Check("elbow flexion moves the hand forward", HandElbow.X, 0.05, 1.0, "m", "anatomy");
		B.Check("ankle dorsiflexion lifts the toe", Toe.Z - DistalWorld(ESeg::FootL, { 0.2, 0, 0 }).Z, 0.05, 1.0, "m", "anatomy");
		B.Check("trunk flexion leans the thorax forward", Neck.X - Neck0.X, 0.05, 1.0, "m", "anatomy");
	}
}
