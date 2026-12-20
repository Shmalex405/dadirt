// RiderDynamicsBench.cpp — the rider and bike as one coupled system:
//   riderair    in free flight, the rider's body English pitches the bike while
//               the pair's angular momentum stays exactly what it was
//   ridershaker the bike shaken vertically: the rider's apparent mass at the
//               contacts against frequency, the rider as the first suspension

#include "Bike/Common/BikeCommon.h"
#include "Bike/Rider/RiderRig.h"

#include <cmath>

namespace DaBike::Rider::DynBench
{
	double BikePitchRad(const FRiderRig& Rig)
	{
		const FMat3& R = Rig.Kin.Kin[0].Rot;
		return std::atan2(R.M[0][2], R.M[2][2]);   // rotation about +y: positive = nose DOWN
	}

	FVec3 AngularMomentumAboutCom(const FRiderRig& Rig)
	{
		const FMomentum M = ComputeMomentum(Rig.MB, Rig.Kin, Rig.Gravity);
		return M.AngularAboutOrigin - Cross(M.Com, M.Linear);
	}

	struct FAirResult
	{
		double PitchDeg = 0.0;        // bike pitch change during the action, + nose down
		double LDrift = 0.0;          // worst change of angular momentum about the CoM, kg m^2/s
		double PDrift = 0.0;          // worst |P - P0 - M g t|, kg m/s
		double PeakGripN = 0.0;
		double BikeLPeak = 0.0;       // the bike's own peak angular momentum about the system CoM, kg m^2/s
		double MgT = 0.0;             // M g t at the end, kg m/s
	};

	/** Free flight: hold for HoldS, then apply Action for ActS. */
	FAirResult Fly(const FRiderIntent& Action, double HoldS, double ActS)
	{
		FRiderRig Rig(ERigMotion::Free);
		FRiderIntent Neutral;
		Rig.Place(Neutral);
		ForwardKinematics(Rig.MB, Rig.S, Rig.Kin);
		const FVec3 L0 = AngularMomentumAboutCom(Rig);
		const FMomentum M0 = ComputeMomentum(Rig.MB, Rig.Kin, Rig.Gravity);
		FAirResult R;
		double PitchStart = 0.0;
		const int Hold = static_cast<int>(HoldS / Rig.Dt);
		const int Act = static_cast<int>(ActS / Rig.Dt);
		for (int I = 0; I < Hold + Act; ++I)
		{
			if (I == Hold)
			{
				PitchStart = BikePitchRad(Rig);
			}
			Rig.Step(PadFor(I < Hold ? Neutral : Action));
			const FVec3 L = AngularMomentumAboutCom(Rig);
			const FMomentum M = ComputeMomentum(Rig.MB, Rig.Kin, Rig.Gravity);
			R.LDrift = std::fmax(R.LDrift, Length(L - L0));
			// The bike's angular momentum about the system CoM, relative to the system's own
			// motion (the fall is common to both and exchanges nothing).
			const FMomentum Mb = ComputeMomentum(Rig.MB, Rig.Kin, Rig.Gravity, 0, 1);
			const FVec3 Vc = M.Linear / M.Mass;
			// L = sum [I w + m (r - rc) x (v - vc)] = L_origin - rc x P - m (r_b - rc) x vc
			const FVec3 Lb = Mb.AngularAboutOrigin - Cross(M.Com, Mb.Linear) - Cross(Mb.Com - M.Com, Vc * Mb.Mass);
			R.BikeLPeak = std::fmax(R.BikeLPeak, Length(Lb));
			R.MgT = M0.Mass * Length(Rig.Gravity) * Rig.Time;
			R.PDrift = std::fmax(R.PDrift, Length(M.Linear - M0.Linear - Rig.Gravity * (M0.Mass * Rig.Time)));
			for (int Side = 0; Side < 2; ++Side)
			{
				R.PeakGripN = std::fmax(R.PeakGripN, Length(Rig.Rider.ContactReport.ForceOnRider[static_cast<int>(Side == 0 ? EContact::GripL : EContact::GripR)]));
			}
		}
		R.PitchDeg = (BikePitchRad(Rig) - PitchStart) / DaBike::KDegToRad;
		return R;
	}

	/** Apparent mass |F/a| of the rider at all contacts at one frequency, kg. */
	double ApparentMass(bool bStand, double Hz, double AccelRms, double& OutPhaseDeg)
	{
		FRiderRig Rig(ERigMotion::Heave);
		FRiderIntent Pose;
		Pose.bStand = bStand;
		Rig.Place(Pose);
		const double W = 2.0 * DaBike::KPi * Hz;
		Rig.HeaveAmpM = AccelRms * std::sqrt(2.0) / (W * W);
		Rig.HeaveHz = Hz;
		const double SettleS = 1.5;
		const int Cycles = std::max(3, static_cast<int>(std::lround(2.0 * Hz)));
		const double MeasureS = Cycles / Hz;
		const FPadState Pad = PadFor(Pose);
		double FRe = 0.0, FIm = 0.0, ARe = 0.0, AIm = 0.0;
		const int Total = static_cast<int>((SettleS + MeasureS) / Rig.Dt);
		const int Start = static_cast<int>(SettleS / Rig.Dt);
		for (int I = 0; I < Total; ++I)
		{
			Rig.Step(Pad);
			if (I < Start)
			{
				continue;
			}
			// Vertical force the bike puts into the rider, all contacts, and the bike's acceleration.
			double Fz = 0.0;
			for (int C = 0; C < KNumContacts; ++C)
			{
				Fz += Rig.Rider.ContactReport.ForceOnRider[C].Z;
			}
			const double T = Rig.Time;
			const double Az = -Rig.HeaveAmpM * W * W * std::sin(W * T);
			FRe += Fz * std::cos(W * T);
			FIm -= Fz * std::sin(W * T);
			ARe += Az * std::cos(W * T);
			AIm -= Az * std::sin(W * T);
		}
		OutPhaseDeg = (std::atan2(FIm, FRe) - std::atan2(AIm, ARe)) / DaBike::KDegToRad;
		return std::hypot(FRe, FIm) / std::hypot(ARe, AIm);
	}
}

DABIKE_BENCH(RiderAir, "riderair", "rider and bike in free flight: body English pitches the bike, momentum is conserved")
{
	using namespace DaBike::Rider;
	using namespace DaBike::Rider::DynBench;
	struct FCase { const char* Name; FRiderIntent Act; double Sign; };
	FRiderIntent Push, Pull, HipsBack, HipsFwd;
	Push.BarPush = 1.0;
	Pull.BarPush = -1.0;
	HipsBack.HipForeAft = -1.0;
	HipsFwd.HipForeAft = 1.0;
	const FCase Cases[] = {
		{ "push the bars away", Push, 1.0 },
		{ "pull the bars in", Pull, -1.0 },
		{ "hips back", HipsBack, 0.0 },
		{ "hips forward", HipsFwd, 0.0 },
	};
	B.Section("0.4 s of neutral flight, then 0.6 s of the action (bike + rider thrown together, at rest)");
	B.Printf("  %-22s %14s %18s %16s %14s", "action", "bike pitch deg", "dL about CoM", "dP - M g t", "peak grip N");
	double PushPitch = 0.0, PullPitch = 0.0;
	for (const FCase& C : Cases)
	{
		const FAirResult R = Fly(C.Act, 0.4, 0.6);
		B.Printf("  %-22s %+14.2f %15.2e %16.2e %14.0f   (bike's own L peak %.2f kg m^2/s)", C.Name, R.PitchDeg, R.LDrift, R.PDrift, R.PeakGripN, R.BikeLPeak);
		// Momentum is a nonlinear function of joint coordinates, so RK4 holds it to its
		// truncation error, not to rounding: judge it against what is being exchanged.
		B.Check("angular momentum drift / momentum the bike exchanges", R.LDrift / std::fmax(R.BikeLPeak, 1e-9) * 100.0, 0.0, 5.0, "%",
			"internal forces only: contacts act at one point on both bodies (rule 8); RK4 truncation");
		B.Check("linear momentum drift / M g t", R.PDrift / R.MgT * 100.0, 0.0, 0.2, "%", "Newton; RK4 truncation");
		if (C.Sign > 0.0)
		{
			PushPitch = R.PitchDeg;
		}
		else if (C.Sign < 0.0)
		{
			PullPitch = R.PitchDeg;
		}
	}
	B.Check("pushing the bars pitches the nose down", PushPitch, 0.5, 45.0, "deg",
		"motocross technique: push the bars to bring the front down in the air");
	B.Check("pulling the bars pitches the nose up", -PullPitch, 0.5, 45.0, "deg", "the same, reversed");
}

DABIKE_BENCH(RiderShaker, "ridershaker", "bike shaken vertically at 1 m/s^2 rms: the rider's apparent mass against frequency")
{
	using namespace DaBike::Rider;
	using namespace DaBike::Rider::DynBench;
	const double Freqs[] = { 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 5.0, 6.0, 8.0 };
	const double Static = FRiderSpec{}.BodyMassKg;   // placeholder for the printout; replaced below
	(void)Static;
	for (int Pose = 0; Pose < 2; ++Pose)
	{
		const bool bStand = Pose == 0;
		const double Mass = BuildRider(FRiderSpec{}).TotalMassKg;
		B.Section(bStand ? "standing on the pegs, knees bent, holding the bars" : "seated, boots on the pegs, holding the bars");
		B.Printf("  %6s %12s %10s %8s", "Hz", "|M| kg", "|M| / m", "phase");
		double BestHz = 0.0, Best = 0.0;
		for (double Hz : Freqs)
		{
			double Phase = 0.0;
			const double M = ApparentMass(bStand, Hz, 1.0, Phase);
			B.Printf("  %6.1f %12.1f %10.2f %8.0f", Hz, M, M / Mass, Phase);
			if (M > Best)
			{
				Best = M;
				BestHz = Hz;
			}
		}
		B.Printf("  principal resonance near %.1f Hz, peak %.2f x static mass", BestHz, Best / Mass);
		if (bStand)
		{
			B.Check("standing resonance", BestHz, 2.0, 6.0, "Hz",
				"Matsumoto & Griffin 1998 at 1 m/s^2: 5.5 Hz legs straight, 2.75 Hz legs bent [secondary]");
		}
		else
		{
			B.Check("seated resonance", BestHz, 3.0, 7.0, "Hz",
				"Fairley & Griffin 1989: 4-6 Hz; Toward & Griffin 2010 at 1 m/s^2: 3.9 Hz");
		}
	}
}
