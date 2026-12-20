// RiderStaticBench.cpp — the rider settled on a held bike in each posture:
// where his weight goes (pegs, seat, bars, knees), the axle split with and
// without him, his CoM and inertia, and the combined bike + rider.

#include "Bike/Common/BikeCommon.h"
#include "Bike/Rider/RiderRig.h"

#include <cmath>

namespace DaBike::Rider::StaticBench
{
	struct FPosture
	{
		const char* Name;
		FRiderIntent Intent;
	};

	std::vector<FPosture> Postures()
	{
		std::vector<FPosture> P;
		FRiderIntent Seated;
		Seated.bStand = false;
		P.push_back({ "seated", Seated });
		FRiderIntent Standing;
		P.push_back({ "standing", Standing });
		FRiderIntent Attack;
		Attack.HipForeAft = -0.5;
		Attack.bBrace = true;
		P.push_back({ "attack (hips back, braced)", Attack });
		FRiderIntent Forward;
		Forward.HipForeAft = 0.8;
		P.push_back({ "standing, hips forward", Forward });
		return P;
	}

	/** Max speed of any rider segment origin relative to the bike, m/s. */
	double MaxRelativeSpeed(const FRiderRig& Rig)
	{
		double Max = 0.0;
		const FBodyKinematics& FK = Rig.Kin.Kin[0];
		for (int I = 0; I < KNumSeg; ++I)
		{
			const FBodyKinematics& K = Rig.Kin.Kin[Rig.Rider.RiderFirst + I];
			const FVec3 PLocal = FK.Rot.Transposed() * (K.Pos - FK.Pos);
			const FVec3 V = WorldPointVelocity(K, {}) - WorldPointVelocity(FK, PLocal);
			Max = std::fmax(Max, Length(V));
		}
		return Max;
	}
}

DABIKE_BENCH(RiderStatic, "riderstatic", "rider settled on a held bike: peg / seat / bar / knee loads, axle split, CoM and inertia")
{
	using namespace DaBike::Rider;
	using namespace DaBike::Rider::StaticBench;
	const double SettleS = 4.0;

	for (const FPosture& Post : Postures())
	{
		FRiderRig Rig(ERigMotion::Held);
		Rig.Place(Post.Intent);
		const FPadState Pad = PadFor(Post.Intent);
		const int Steps = static_cast<int>(SettleS / Rig.Dt);
		for (int I = 0; I < Steps; ++I)
		{
			Rig.Step(Pad);
		}
		const FRiderSystem& R = Rig.Rider;
		const FRiderLoads L = R.Loads(Rig.MB, Rig.Kin);
		const double W = R.Model.TotalMassKg * DaBike::KGravity;
		B.Section(Post.Name);
		B.Printf("  rider %.1f kg all-up (%.1f kg body + %.1f kg gear), weight %.0f N", R.Model.TotalMassKg, R.Model.BodyMassKg, R.Model.GearMassKg, W);
		B.Printf("  load on the bike, N (x fwd, z up):   x       y       z     share of weight");
		const auto Row = [&](const char* Name, const FVec3& F)
		{
			B.Printf("    %-18s %7.1f %7.1f %7.1f     %5.1f %%", Name, F.X, F.Y, F.Z, -F.Z / W * 100.0);
		};
		Row("left peg", L.Peg[0]);
		Row("right peg", L.Peg[1]);
		Row("seat", L.Seat);
		Row("left grip", L.Grip[0]);
		Row("right grip", L.Grip[1]);
		Row("left knee", L.Knee[0]);
		Row("right knee", L.Knee[1]);
		Row("total", L.Total);
		B.Printf("  rider CoM (frame coords, pivot origin): x %.3f  y %.3f  z %.3f m; above ground %.3f m",
			L.ComFrame.X, L.ComFrame.Y, L.ComFrame.Z, L.ComFrame.Z - Rig.Rider.Contacts.Touch.GroundZ);
		B.Printf("  rider inertia about his CoM: roll %.2f  pitch %.2f  yaw %.2f kg m^2",
			L.InertiaCom.M[0][0], L.InertiaCom.M[1][1], L.InertiaCom.M[2][2]);
		B.Printf("  pelvis target vs actual (frame): target x %.3f z %.3f", R.Plan.PelvisTargetFrame.X, R.Plan.PelvisTargetFrame.Z);
		const FVec3 PelvisNow = Rig.Kin.Kin[0].Rot.Transposed() * (Rig.Kin.Kin[R.RiderFirst].Pos - Rig.Kin.Kin[0].Pos);
		B.Printf("                                     actual x %.3f z %.3f", PelvisNow.X, PelvisNow.Z);

		// Joint angles and how hard each muscle group works.
		B.Printf("  joint                      angle deg (target)                 muscle use, %% of available");
		for (int I = 1; I < KNumSeg; ++I)
		{
			const FJointSpec& J = R.Model.Joints[I];
			double A[3], Ad[3];
			AnatomicalState(R.Model, R.RiderFirst, Rig.MB, Rig.S, static_cast<ESeg>(I), A, Ad);
			char Buf[256];
			int N = std::snprintf(Buf, sizeof(Buf), "    %-14s", J.Name);
			for (int K = 0; K < J.NumAxes; ++K)
			{
				N += std::snprintf(Buf + N, sizeof(Buf) - N, " %6.1f(%6.1f)", A[K] / DaBike::KDegToRad,
					R.Plan.Joints.Target[I][K] / DaBike::KDegToRad);
			}
			for (int K = J.NumAxes; K < 3; ++K)
			{
				N += std::snprintf(Buf + N, sizeof(Buf) - N, "               ");
			}
			for (int K = 0; K < J.NumAxes; ++K)
			{
				N += std::snprintf(Buf + N, sizeof(Buf) - N, " %5.0f", R.MuscleReport.Saturation[I][K] * 100.0);
			}
			B.Printf("%s", Buf);
		}

		double Front = 0.0, Rear = 0.0;
		Rig.AxleLoads(Front, Rear);
		const double BikeW = Rig.BikeSpec.MassKg * DaBike::KGravity;
		const double BikeFront = BikeW * (Rig.BikeSpec.Com.X - Rig.Rider.Contacts.Touch.RearContactX)
			/ (Rig.Rider.Contacts.Touch.FrontContactX - Rig.Rider.Contacts.Touch.RearContactX);
		B.Printf("  axle loads: bike alone %.1f %% front; with rider %.0f N front / %.0f N rear = %.1f %% front",
			BikeFront / BikeW * 100.0, Front, Rear, Front / (Front + Rear) * 100.0);
		B.Printf("  rider / (rider + bike) mass: %.1f %%", R.Model.TotalMassKg / (R.Model.TotalMassKg + Rig.BikeSpec.MassKg) * 100.0);

		B.Check("contact loads carry the rider's weight", -L.Total.Z / W, 0.995, 1.005, "x weight", "statics: settled on a held bike");
		B.Check("settled (fastest segment vs bike)", MaxRelativeSpeed(Rig), 0.0, 0.03, "m/s",
			"4 s after placing; a person standing still keeps swaying at cm/s [typical, confirm]");
		if (!Post.Intent.bStand)
		{
			B.Check("seat share seated", -L.Seat.Z / W, 0.5, 0.95, "x weight", "[typical, confirm] most weight on the seat");
		}
		else
		{
			B.Check("seat load standing", -L.Seat.Z, 0.0, 1.0, "N", "standing riders are off the seat");
			if (Post.Intent.HipForeAft <= 0.0)
			{
				B.Check("peg share standing", -(L.Peg[0].Z + L.Peg[1].Z) / W, 0.80, 1.05, "x weight",
					"standing centred or hips back: weight on the boots, light hands (coaching)");
			}
			else
			{
				B.Check("bars carry more with the hips forward", -(L.Grip[0].Z + L.Grip[1].Z) / W, 0.12, 0.60, "x weight",
					"statics: the CoM moves ahead of the pegs, so the hands take the difference");
			}
		}
	}
}
