// AntiSquat.cpp — chain line, anti-squat two ways, telescopic anti-dive; the
// "antisquat" bench.

#include "Bike/Chassis/AntiSquat.h"
#include "Bike/Chassis/ChassisBenchRef.h"
#include "Bike/Chassis/ChassisMass.h"

#include <cmath>

namespace DaBike::Chassis
{
	namespace AntiSquatDetail
	{
		/** Upper common tangent of a front circle (C1, R1) and a rear circle (C2, R2):
		 *  both circles below the line. Tangent points P1 = C1 + R1 n, P2 = C2 + R2 n
		 *  with n the upward unit normal; tangency needs (C1 - C2) . n = R2 - R1. */
		inline void UpperTangent(const FVec2& C1, double R1, const FVec2& C2, double R2, FVec2& OutP1, FVec2& OutP2, FVec2& OutN)
		{
			const FVec2 D = C1 - C2;
			const double L = D.Length();
			const FVec2 Dh = D * (1.0 / L);
			const FVec2 N0(-Dh.Z, Dh.X);                       // left of rear->front: up
			const double SinG = Clamp((R2 - R1) / L, -1.0, 1.0);
			const double CosG = std::sqrt(1.0 - SinG * SinG);
			OutN = N0 * CosG + Dh * SinG;
			OutP1 = C1 + OutN * R1;
			OutP2 = C2 + OutN * R2;
		}
	}

	FChainLine ChainTopRun(const FChassis& C, double RearWheelTravelM, int FrontTeeth, int RearTeeth)
	{
		using AntiSquatDetail::UpperTangent;
		FChainLine L;
		const FDriveSpec& D = C.Spec.Drive;
		L.FrontRadiusM = SprocketPitchRadiusM(FrontTeeth, D.ChainPitchM);
		L.RearRadiusM = SprocketPitchRadiusM(RearTeeth, D.ChainPitchM);
		const FVec2 Axle = RearAxleAt(C, RearWheelTravelM);
		FVec2 N;
		UpperTangent(D.CountershaftCentre, L.FrontRadiusM, Axle, L.RearRadiusM, L.FrontTangent, L.RearTangent, N);
		L.FreeRunAbovePivotM = L.RearTangent.Dot(N);       // pivot is the origin
		if (L.FreeRunAbovePivotM < D.ChainSliderRadiusM)
		{
			// The run would pass through the slider: it wraps over it instead, and
			// the pull on the swingarm acts along the countershaft-to-slider span.
			FVec2 Ns;
			UpperTangent(D.CountershaftCentre, L.FrontRadiusM, FVec2(), D.ChainSliderRadiusM, L.FrontTangent, L.RearTangent, Ns);
			L.bOnSlider = true;
		}
		L.Direction = (L.FrontTangent - L.RearTangent).Normalized();
		return L;
	}

	FAntiSquat AntiSquatAt(const FChassis& C, double ForkTravelM, double RearWheelTravelM, double CoGHeightM, int FrontTeeth, int RearTeeth)
	{
		FAntiSquat A;
		const FGroundPose P = PlaceOnGround(C, ForkTravelM, RearWheelTravelM);
		const FChainLine Chain = ChainTopRun(C, RearWheelTravelM, FrontTeeth, RearTeeth);
		A.bOnSlider = Chain.bOnSlider;

		// Everything in ground axes, relative to the pivot
		const FVec2 Pivot = FrameToGround(P, FVec2());
		const FVec2 Contact = FVec2(P.RearContactX, 0.0) - Pivot;
		const FVec2 Axle = FrameToGround(P, P.RearAxle) - Pivot;
		const FVec2 ChainPoint = FrameToGround(P, Chain.FrontTangent) - Pivot;
		const FVec2 ChainDir = FrameDirToGround(P, Chain.Direction);
		A.ChainAngleRad = std::atan2(ChainDir.Z, ChainDir.X);
		A.ChainArmAbovePivotM = Plane::Cross(ChainDir, FVec2() - ChainPoint) * -1.0;   // signed distance of the line above the pivot

		// Per unit traction: chain tension from the wheel's torque balance about the axle
		const double Traction = 1.0;
		const double Tension = Traction * C.Spec.RearTyreRadiusM / Chain.RearRadiusM;
		const double Transfer = Traction * CoGHeightM / P.WheelbaseM;   // extra rear load from the pitching moment
		const double MTraction = Plane::MomentY(Contact, FVec2(Traction, 0.0));
		const double MChain = Plane::MomentY(ChainPoint, ChainDir * Tension);
		const double MTransfer = Plane::MomentY(Contact, FVec2(0.0, Transfer));
		A.Percent = -(MTraction + MChain) / MTransfer * 100.0;

		// Foale's construction: chain line meets the swingarm line (pivot -> axle)
		FVec2 Ic;
		double Slope;
		if (Plane::LineIntersect(FVec2(), Axle, ChainPoint, ChainDir, Ic))
		{
			Slope = (Ic.Z - Contact.Z) / (Ic.X - Contact.X);
			A.InstantCentreGround = Ic + Pivot;
		}
		else
		{
			Slope = ChainDir.Z / ChainDir.X;               // parallel: the centre is at infinity along the chain
		}
		A.SquatLineAngleRad = std::atan(Slope);
		A.PercentGraphical = Slope * P.WheelbaseM / CoGHeightM * 100.0;
		return A;
	}
}

// ---------------------------------------------------------------------------
// Bench
// ---------------------------------------------------------------------------

DABIKE_BENCH(ChassisAntiSquat, "antisquat", "chain anti-squat against travel for three gearings; telescopic anti-dive")
{
	using namespace DaBike;
	using namespace DaBike::Chassis;
	auto Mm = [](double M) { return M / KMmToM; };
	auto Deg = [](double R) { return R / KDegToRad; };

	const FChassisSpec Spec;
	const FChassis C = BuildChassis(Spec);
	const FBikeMassSpec MS;
	const std::vector<FMassItem> Parts = ReferenceBikeParts(C, MS);
	const FRiderPose Rider = PoseRider(C, FRiderSpec(), ERiderPosture::Seated);
	const FDriveSpec& D = Spec.Drive;

	// Fork travel follows the rear in this table: the pitch that a pure rear
	// motion causes is small; hold the fork at its race-sag value.
	const double ForkAtSag = 0.061;
	auto CoGHeight = [&](double RearTravel)
	{
		const FBikeMassProps M = ComputeBikeMass(C, Parts, ForkAtSag, RearTravel);
		const FSystemMass S = CombineWithRider(M, &Rider);
		return FrameToGround(PlaceOnGround(C, ForkAtSag, RearTravel), S.CoG).Z;
	};

	B.Section("chain line, stock 13/49 (520 pitch 15.875 mm: sprocket pitch radii 13T 33.2 mm, 49T 123.9 mm)");
	B.Printf("  countershaft (%.0f, %.0f) mm; chain slider modelled as a %.0f mm circle about the pivot", Mm(D.CountershaftCentre.X), Mm(D.CountershaftCentre.Z), Mm(D.ChainSliderRadiusM));
	B.Printf("  wheel   free run above   wraps    chain pull    pull line above");
	B.Printf("  travel  the pivot        slider   angle         the pivot");
	for (double W = 0.0; W <= Spec.Swingarm.RearWheelTravelM + 1e-9; W += 0.05)
	{
		const FChainLine L = ChainTopRun(C, W, D.FrontSprocketTeeth, D.RearSprocketTeeth);
		const FAntiSquat A = AntiSquatAt(C, ForkAtSag, W, CoGHeight(W), D.FrontSprocketTeeth, D.RearSprocketTeeth);
		B.Printf("  %5.0f   %6.1f mm        %s      %+6.2f deg    %+6.1f mm", Mm(W), Mm(L.FreeRunAbovePivotM), L.bOnSlider ? "yes" : "no ",
			Deg(A.ChainAngleRad), Mm(A.ChainArmAbovePivotM));
	}

	B.Section("anti-squat % against rear travel (80 kg rider seated, CoG height from the pose; fork at its race sag)");
	struct FGear { int F; int R; const char* Name; };
	const FGear Gears[] = { { 13, 49, "13/49 stock" }, { 12, 49, "12/49" }, { 14, 49, "14/49" }, { 13, 48, "13/48" }, { 13, 50, "13/50" } };
	B.Printf("  travel  CoG h   %-12s %-12s %-12s %-12s %-12s", Gears[0].Name, Gears[1].Name, Gears[2].Name, Gears[3].Name, Gears[4].Name);
	double MaxDisagree = 0.0;
	for (double W = 0.0; W <= Spec.Swingarm.RearWheelTravelM + 1e-9; W += 0.025)
	{
		const double H = CoGHeight(W);
		double V[5];
		for (int G = 0; G < 5; ++G)
		{
			const FAntiSquat A = AntiSquatAt(C, ForkAtSag, W, H, Gears[G].F, Gears[G].R);
			V[G] = A.Percent;
			if (!A.bOnSlider)
			{
				// Foale's construction assumes the pull line is the free run, tangent to
				// the rear sprocket; on the slider only the moment method holds.
				MaxDisagree = std::max(MaxDisagree, std::fabs(A.Percent - A.PercentGraphical));
			}
		}
		B.Printf("  %5.0f   %4.0f    %6.1f       %6.1f       %6.1f       %6.1f       %6.1f", Mm(W), Mm(H), V[0], V[1], V[2], V[3], V[4]);
	}

	const double WSag = 0.089;   // race sag at the manual's settings, 80 kg rider (sag bench)
	const double HSag = CoGHeight(WSag);
	const FAntiSquat Stock = AntiSquatAt(C, ForkAtSag, WSag, HSag, 13, 49);
	const FAntiSquat Small = AntiSquatAt(C, ForkAtSag, WSag, HSag, 12, 49);
	const FAntiSquat Big = AntiSquatAt(C, ForkAtSag, WSag, HSag, 14, 49);
	const FAntiSquat Top = AntiSquatAt(C, ForkAtSag, 0.0, CoGHeight(0.0), 13, 49);
	const FAntiSquat Bottom = AntiSquatAt(C, ForkAtSag, Spec.Swingarm.RearWheelTravelM, CoGHeight(Spec.Swingarm.RearWheelTravelM), 13, 49);
	B.Printf("  at race sag (89 mm): squat line %.1f deg, instant centre (%.0f, %.0f) mm in ground coords; graphical %.1f %%",
		Deg(Stock.SquatLineAngleRad), Mm(Stock.InstantCentreGround.X), Mm(Stock.InstantCentreGround.Z), Stock.PercentGraphical);
	B.Printf("  on the slider the pull line is tangent to the slider (a circle about the pivot), so its lever is the slider radius for any");
	B.Printf("  countershaft sprocket: only the rear sprocket (through the chain tension) changes anti-squat there.");
	B.Check("moment method equals Foale's construction (chain running free)", MaxDisagree, 0.0, 1.0e-6, "% points", "two derivations of the same statics");
	B.Check("anti-squat at race sag, stock gearing", Stock.Percent, 70.0, 130.0, "%", "[literature] datamc: 'at static sag anti-squat is close to 100 percent'");
	B.Check("anti-squat falls through the travel", Top.Percent - Bottom.Percent, 0.0, 1000.0, "% points", "[literature] datamc / Foale: typically decreases as travel increases");
	const FAntiSquat Small200 = AntiSquatAt(C, ForkAtSag, 0.200, CoGHeight(0.200), 12, 49);
	const FAntiSquat Big200 = AntiSquatAt(C, ForkAtSag, 0.200, CoGHeight(0.200), 14, 49);
	B.Printf("  countershaft 12 vs 14 teeth: %+.1f points at race sag (chain on the slider), %+.1f points at 200 mm (chain free)",
		Small.Percent - Big.Percent, Small200.Percent - Big200.Percent);
	B.Check("a smaller countershaft sprocket adds anti-squat (chain free)", Small200.Percent - Big200.Percent, 0.0, 1000.0, "% points",
		"geometry: the top run leaves a smaller sprocket lower, nearer the pivot (datamc gearing discussion)");

	B.Section("front: geometric anti-dive of the telescopic fork under braking");
	const FGroundPose PB = PlaceOnGround(C, 0.150, 0.040);
	const FBikeMassProps MB = ComputeBikeMass(C, Parts, 0.150, 0.040);
	const double HB = FrameToGround(PB, CombineWithRider(MB, &Rider).CoG).Z;
	B.Printf("  braking pose (fork 150 mm, rear 40 mm): rake %.1f deg, wheelbase %.0f mm, CoG %.0f mm high", Deg(PB.RakeRad), Mm(PB.WheelbaseM), Mm(HB));
	B.Printf("  anti-dive = -tan(rake) x wheelbase / CoG height = %.0f %%: the brake force's own push along the fork adds %.0f %% to the dive", TelescopicAntiDivePercent(PB.RakeRad, PB.WheelbaseM, HB),
		-TelescopicAntiDivePercent(PB.RakeRad, PB.WheelbaseM, HB));
	B.Check("telescopic fork anti-dive is negative", TelescopicAntiDivePercent(PB.RakeRad, PB.WheelbaseM, HB), -1000.0, 0.0, "%",
		"[literature] a raked slider has no reaction path; the brake force pushes it in (Foale, Cossalter)");
}
