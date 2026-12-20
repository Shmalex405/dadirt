// RearLinkage.cpp — exact position and velocity solution of the swingarm,
// relay arm, connecting rod and shock; the "linkage" bench. Pure functions:
// every solve depends only on the linkage and the angle or travel it is
// given (README rule 8), so RK4's trial states get the same answer every time.

#include "Bike/Chassis/RearLinkage.h"
#include "Bike/Chassis/ChassisBenchRef.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Chassis
{
	namespace LinkageDetail
	{
		/** Rotates V by Angle in the ordinary plot sense (+x toward +z). */
		inline FVec2 RotatePlot(const FVec2& V, double Angle)
		{
			const double C = std::cos(Angle);
			const double S = std::sin(Angle);
			return FVec2(C * V.X - S * V.Z, S * V.X + C * V.Z);
		}

		/** Shock eye position for a swingarm rotation, without needing the shock
		 *  top mount (used to solve that mount). Returns false past toggle. */
		inline bool ShockEyeAt(const FRearLinkage& L, double Rotation, FVec2& OutR, FVec2& OutA, FVec2& OutS)
		{
			OutR = Plane::RotateY(L.R0, Rotation);
			if (!Plane::CircleIntersect(OutR, L.RelayRA, L.F, L.Spec.RodLengthM, L.bRodBranchLeft, OutA))
			{
				return false;
			}
			const double AngleA = Plane::PlotAngle(OutA - OutR);
			OutS = OutR + FVec2(std::cos(AngleA + L.RelayAngleAS), std::sin(AngleA + L.RelayAngleAS)) * L.RelayRS;
			return true;
		}
	}

	double WheelTravelAtRotation(const FRearLinkage& L, double RotationRad)
	{
		return Plane::RotateY(L.Arm.RearAxleAtFullExtension, RotationRad).Z - L.Arm.RearAxleAtFullExtension.Z;
	}

	double RotationAtWheelTravel(const FRearLinkage& L, double WheelTravelM)
	{
		// Axle on a circle of radius Ls about the pivot, behind it: z = Ls sin(asin(z0/Ls) + psi)
		const double Ls = L.SwingarmLengthM;
		const double Z0 = L.Arm.RearAxleAtFullExtension.Z;
		const double Z = Clamp(Z0 + WheelTravelM, -Ls, Ls);
		return std::asin(Z / Ls) - std::asin(Z0 / Ls);
	}

	FRearState SolveRearAtRotation(const FRearLinkage& L, double RotationRad)
	{
		FRearState St;
		St.SwingarmRotationRad = RotationRad;
		St.RearAxle = Plane::RotateY(L.Arm.RearAxleAtFullExtension, RotationRad);
		St.WheelTravelM = St.RearAxle.Z - L.Arm.RearAxleAtFullExtension.Z;
		if (!LinkageDetail::ShockEyeAt(L, RotationRad, St.RelayPivot, St.RodPin, St.ShockEye))
		{
			return St;   // bValid stays false: the rod cannot reach, the linkage is past toggle
		}
		const FVec2 ShockAxis = St.ShockEye - L.T;
		St.ShockLengthM = ShockAxis.Length();
		St.ShockStrokeM = L.ShockLengthExtendedM - St.ShockLengthM;

		// Velocity analysis for a unit swingarm rate about +y.
		// Loop closure at A: v_R + w_relay x (A - R) = w_rod x (A - F).
		const FVec2 VR = Plane::CrossY(1.0, St.RelayPivot);
		const FVec2 Ra = St.RodPin - St.RelayPivot;
		const FVec2 Rc = St.RodPin - L.F;
		const double Det = -Plane::Cross(Ra, Rc);
		if (std::fabs(Det) < 1.0e-12)
		{
			return St;   // exactly at toggle: rates are infinite
		}
		St.RelayOmegaPerSwing = -VR.Dot(Rc) / Det;
		St.RodOmegaPerSwing = -VR.Dot(Ra) / Det;
		const FVec2 VS = VR + Plane::CrossY(St.RelayOmegaPerSwing, St.ShockEye - St.RelayPivot);
		St.StrokeRatePerRad = -ShockAxis.Normalized().Dot(VS);
		St.WheelRatePerRad = Plane::CrossY(1.0, St.RearAxle).Z;
		St.LeverageRatio = St.StrokeRatePerRad > 0.0 ? St.WheelRatePerRad / St.StrokeRatePerRad : 0.0;

		const FVec2 ToR = (St.RelayPivot - St.RodPin).Normalized();
		const FVec2 ToF = (L.F - St.RodPin).Normalized();
		St.TransmissionAngleRad = std::acos(Clamp(ToR.Dot(ToF), -1.0, 1.0));
		St.bValid = true;
		return St;
	}

	FRearState SolveRearAtWheelTravel(const FRearLinkage& L, double WheelTravelM)
	{
		return SolveRearAtRotation(L, RotationAtWheelTravel(L, WheelTravelM));
	}

	FRearState SolveRearAtShockStroke(const FRearLinkage& L, double StrokeM)
	{
		if (StrokeM <= 0.0)
		{
			return SolveRearAtRotation(L, 0.0);
		}
		if (StrokeM >= L.Spec.ShockStrokeM)
		{
			return SolveRearAtRotation(L, L.MaxRotationRad);
		}
		const double Rot = SolveBisect([&L, StrokeM](double Psi)
		{
			return SolveRearAtRotation(L, Psi).ShockStrokeM - StrokeM;
		}, 0.0, L.MaxRotationRad, 1.0e-12);
		return SolveRearAtRotation(L, Rot);
	}

	FRearLinkage BuildRearLinkage(const FSwingarmSpec& Arm, const FRearLinkageSpec& Spec)
	{
		FRearLinkage L;
		L.Arm = Arm;
		L.Spec = Spec;
		L.SwingarmLengthM = Arm.RearAxleAtFullExtension.Length();
		L.R0 = Spec.RelayPivotOnSwingarm;
		L.F = Spec.RodFrameMount;
		// Close the loop at the catalogue rod length, along the measured rod line
		L.A0 = L.F + (Spec.RodPinOnRelay - L.F).Normalized() * Spec.RodLengthM;
		L.S0 = Spec.ShockEyeOnRelay;
		L.RelayRA = (L.A0 - L.R0).Length();
		L.RelayRS = (L.S0 - L.R0).Length();
		L.RelayAngleAS = Plane::PlotAngle(L.S0 - L.R0) - Plane::PlotAngle(L.A0 - L.R0);
		L.bRodBranchLeft = Plane::Cross(L.F - L.R0, L.A0 - L.R0) > 0.0;

		const double FullRotation = RotationAtWheelTravel(L, Arm.RearWheelTravelM);
		if (Spec.bSolveShockTopMount)
		{
			// The top mount is ShockLengthExtended from S at full extension and
			// (ShockLengthExtended - ShockStroke) from S at full travel: two circles.
			FVec2 RFull, AFull, SFull;
			FVec2 TLeft, TRight;
			const bool bReach = LinkageDetail::ShockEyeAt(L, FullRotation, RFull, AFull, SFull);
			const double LBottom = Spec.ShockLengthExtendedM - Spec.ShockStrokeM;
			const bool bL = bReach && Plane::CircleIntersect(L.S0, Spec.ShockLengthExtendedM, SFull, LBottom, true, TLeft);
			const bool bR = bReach && Plane::CircleIntersect(L.S0, Spec.ShockLengthExtendedM, SFull, LBottom, false, TRight);
			L.bShockTopSolved = bL && bR;
			L.T = (TLeft.Z > TRight.Z) ? TLeft : TRight;   // the frame mount is the one above the linkage
		}
		else
		{
			L.T = Spec.ShockTopMount;
			L.bShockTopSolved = true;
		}
		L.ShockLengthExtendedM = (L.S0 - L.T).Length();

		// Where the shock bottoms: full travel when the mount was solved from it;
		// with a given mount, step out until the stroke is used up (or the rod
		// toggles), then bisect.
		L.MaxRotationRad = FullRotation;
		if (!Spec.bSolveShockTopMount)
		{
			const double Step = 0.25 * KDegToRad;
			double Hi = 0.0;
			while (Hi < 0.5 * KPi)
			{
				const FRearState S = SolveRearAtRotation(L, Hi + Step);
				if (!S.bValid || S.ShockStrokeM >= Spec.ShockStrokeM)
				{
					break;
				}
				Hi += Step;
			}
			const FRearState Next = SolveRearAtRotation(L, Hi + Step);
			L.MaxRotationRad = (Next.bValid && Next.ShockStrokeM >= Spec.ShockStrokeM)
				? SolveBisect([&L](double Psi) { return SolveRearAtRotation(L, Psi).ShockStrokeM - L.Spec.ShockStrokeM; }, Hi, Hi + Step, 1.0e-13)
				: Hi;
		}
		return L;
	}

	double RaceTechRiseInRatePercent(const FRearLinkage& L)
	{
		const double Lo = SolveRearAtWheelTravel(L, 50.0 * KMmToM).LeverageRatio;
		const double Hi = SolveRearAtWheelTravel(L, 250.0 * KMmToM).LeverageRatio;
		return Lo > 0.0 ? (Lo - Hi) / Lo * 100.0 : 0.0;
	}
}

// ---------------------------------------------------------------------------
// Bench: the linkage dyno sheet
// ---------------------------------------------------------------------------

namespace DaBike::Chassis::LinkageBench
{
	inline double Mm(double M) { return M / KMmToM; }
	inline double Deg(double R) { return R / KDegToRad; }

	/** Wheel travel where the rod can no longer reach (toggle), searching past full travel. */
	inline double ToggleTravelM(const FRearLinkage& L)
	{
		double Rot = 0.0;
		const double Step = 0.1 * KDegToRad;
		while (Rot < 0.5 * KPi && SolveRearAtRotation(L, Rot + Step).bValid)
		{
			Rot += Step;
		}
		return WheelTravelAtRotation(L, Rot);
	}

	inline void PrintCurve(FBench& B, const FRearLinkage& L)
	{
		B.Printf("  wheel   shock   shock    LR      wheel rate   transm.  relay arm");
		B.Printf("  travel  stroke  length  dW/ds   (54 N/mm)    angle    turned");
		B.Printf("  mm      mm      mm      -       N/mm         deg      deg");
		const double Travel = L.Arm.RearWheelTravelM;
		const double Steps[] = { 0, 25, 50, 75, 100, 125, 150, 175, 200, 225, 250, 275 };
		const FRearState Top = SolveRearAtRotation(L, 0.0);
		auto Row = [&](double WMm)
		{
			const FRearState S = SolveRearAtWheelTravel(L, WMm * KMmToM);
			const double Turned = Plane::PlotAngle(S.RodPin - S.RelayPivot) - Plane::PlotAngle(Top.RodPin - Top.RelayPivot);
			B.Printf("  %6.1f  %6.1f  %6.1f  %5.3f   %6.2f       %6.1f   %6.1f",
				Mm(S.WheelTravelM), Mm(S.ShockStrokeM), Mm(S.ShockLengthM), S.LeverageRatio,
				WheelRateNPerM(S, BenchRef::ShockSpringRateNPerM) * KMmToM, Deg(S.TransmissionAngleRad), Deg(Turned));
		};
		for (double W : Steps)
		{
			if (W < Mm(Travel))
			{
				Row(W);
			}
		}
		Row(Mm(Travel));
	}

	inline void PrintPoints(FBench& B, const FRearLinkage& L)
	{
		B.Printf("  pivot set at full extension (frame: origin swingarm pivot, x fwd, z up), mm:");
		B.Printf("    rear axle          (%7.1f, %7.1f)   swingarm length %.1f", Mm(L.Arm.RearAxleAtFullExtension.X), Mm(L.Arm.RearAxleAtFullExtension.Z), Mm(L.SwingarmLengthM));
		B.Printf("    relay pivot R      (%7.1f, %7.1f)   on the swingarm, %.1f from the pivot", Mm(L.R0.X), Mm(L.R0.Z), Mm(L.R0.Length()));
		B.Printf("    rod pin A          (%7.1f, %7.1f)", Mm(L.A0.X), Mm(L.A0.Z));
		B.Printf("    shock eye S        (%7.1f, %7.1f)", Mm(L.S0.X), Mm(L.S0.Z));
		B.Printf("    rod frame mount F  (%7.1f, %7.1f)", Mm(L.F.X), Mm(L.F.Z));
		B.Printf("    shock top mount T  (%7.1f, %7.1f)   %s", Mm(L.T.X), Mm(L.T.Z), L.Spec.bSolveShockTopMount ? "solved from shock length + stroke + wheel travel" : "given");
		B.Printf("    relay arm sides: R-A %.1f  R-S %.1f  A-S %.1f;  rod %.1f;  shock %.1f extended, leans %.1f deg forward at the top",
			Mm(L.RelayRA), Mm(L.RelayRS), Mm((L.S0 - L.A0).Length()), Mm(L.Spec.RodLengthM), Mm(L.ShockLengthExtendedM),
			Deg(std::atan2(L.T.X - L.S0.X, L.T.Z - L.S0.Z)));
	}

	/** Averages a ratio over a band of wheel travel the way a ShockClock does: travel / stroke. */
	inline double BandRatio(const FRearLinkage& L, double W0, double W1)
	{
		const double S0 = SolveRearAtWheelTravel(L, W0).ShockStrokeM;
		const double S1 = SolveRearAtWheelTravel(L, W1).ShockStrokeM;
		return (W1 - W0) / (S1 - S0);
	}
}

DABIKE_BENCH(ChassisLinkage, "linkage", "rear linkage: exact pivot solution, leverage ratio and wheel rate vs travel")
{
	using namespace DaBike;
	using namespace DaBike::Chassis;
	using namespace DaBike::Chassis::LinkageBench;

	const FSwingarmSpec Arm;
	const FRearLinkageSpec Spec;
	const FRearLinkage L = BuildRearLinkage(Arm, Spec);

	B.Section("pivot set (photo-measured; shock top mount solved)");
	PrintPoints(B, L);
	const double PhotoRod = (Spec.RodPinOnRelay - Spec.RodFrameMount).Length();
	B.Check("connecting rod measured on the photo", Mm(PhotoRod), 141.0, 143.0, "mm", "[catalogue] 142.0 mm (Luxon MX), +-1 mm photo resolution");
	B.Check("shock top mount solved", L.bShockTopSolved ? 1.0 : 0.0, 1.0, 1.0, "", "two-circle solve must exist");
	B.Check("shock top mount height above pivot", Mm(L.T.Z), 200.0, 400.0, "mm", "[measured, photo] must sit under the seat, above the pivot: frame cross-member zone");

	B.Section("leverage ratio and wheel rate against wheel travel (54 N/mm spring)");
	PrintCurve(B, L);

	const FRearState Top = SolveRearAtRotation(L, 0.0);
	const FRearState End = SolveRearAtWheelTravel(L, Arm.RearWheelTravelM);
	const double L50 = SolveRearAtWheelTravel(L, 50.0 * KMmToM).LeverageRatio;
	const double L150 = SolveRearAtWheelTravel(L, 150.0 * KMmToM).LeverageRatio;
	const double L250 = SolveRearAtWheelTravel(L, 250.0 * KMmToM).LeverageRatio;
	const double Rise = RaceTechRiseInRatePercent(L);
	const double ToggleW = ToggleTravelM(L);

	B.Section("against the published numbers");
	B.Printf("  LR top %.3f | 50 mm %.3f | 150 mm %.3f | 250 mm %.3f | bottom %.3f", Top.LeverageRatio, L50, L150, L250, End.LeverageRatio);
	B.Printf("  average LR = travel / stroke = %.1f / %.1f = %.3f", Mm(Arm.RearWheelTravelM), Mm(Spec.ShockStrokeM), Arm.RearWheelTravelM / Spec.ShockStrokeM);
	B.Printf("  wheel rate top %.2f N/mm -> bottom %.2f N/mm (x%.2f); 50 -> 250 mm x%.2f",
		WheelRateNPerM(Top, BenchRef::ShockSpringRateNPerM) * KMmToM, WheelRateNPerM(End, BenchRef::ShockSpringRateNPerM) * KMmToM,
		Top.LeverageRatio * Top.LeverageRatio / (End.LeverageRatio * End.LeverageRatio), L50 * L50 / (L250 * L250));
	B.Printf("  ShockClock-style bands: first 50 mm %.2f, last 50 mm %.2f  (forum measurement of a 2009 KX450F: 2.86 and 1.72)",
		BandRatio(L, 0.0, 0.05), BandRatio(L, Arm.RearWheelTravelM - 0.05, Arm.RearWheelTravelM));
	B.Printf("  transmission angle at A: %.1f deg at top-out, %.1f deg at bottom (Norton's guideline 40-140)", Deg(Top.TransmissionAngleRad), Deg(End.TransmissionAngleRad));
	B.Printf("  rod and relay arm would toggle (lock) at %.1f mm of wheel travel", Mm(ToggleW));

	B.Check("wheel travel at full shock stroke", Mm(End.WheelTravelM), Mm(Arm.RearWheelTravelM) - 0.01, Mm(Arm.RearWheelTravelM) + 0.01, "mm", "[manual, OSM 2027 p. 2-6] 295 mm (by construction of the top-mount solve)");
	B.Check("shock stroke at full wheel travel", Mm(End.ShockStrokeM), Mm(Spec.ShockStrokeM) - 0.01, Mm(Spec.ShockStrokeM) + 0.01, "mm", "[typical, confirm] 137 mm, Reference250 §5");
	B.Check("rising rate: LR at top over LR at bottom", Top.LeverageRatio / End.LeverageRatio, 1.0, 10.0, "", "a link bike's ratio falls through the stroke (Race Tech Help 8: 'negative slope is a rising rate')");
	B.Check("Race Tech % rise in rate (50/150/250 mm)", Rise, 15.0, 33.0, "%", "[measured] Race Tech: '04 KX250F 15 %, '04 YZ250 33 %");
	B.Check("wheel-rate increase, 50 -> 250 mm", L50 * L50 / (L250 * L250), 1.6, 2.6, "x", "[literature] Restackor: dirt-bike links give 'approximately a factor of two increase in spring force through the stroke'");
	B.Check("no toggle within the travel", Mm(ToggleW), Mm(Arm.RearWheelTravelM) + 5.0, 1000.0, "mm", "the rod must reach through full travel with margin");

	// Velocity analysis against a finite difference of the position solution
	const double Wm = 0.15;
	const double H = 1.0e-5;
	const double Rm = RotationAtWheelTravel(L, Wm);
	const FRearState Lo = SolveRearAtRotation(L, Rm - H);
	const FRearState Hi = SolveRearAtRotation(L, Rm + H);
	const double FdLR = (Hi.WheelTravelM - Lo.WheelTravelM) / (Hi.ShockStrokeM - Lo.ShockStrokeM);
	B.Check("analytic LR equals finite difference at 150 mm", SolveRearAtRotation(L, Rm).LeverageRatio / FdLR, 1.0 - 1.0e-6, 1.0 + 1.0e-6, "", "velocity analysis vs position solution");
	B.Check("stroke -> travel -> stroke round trip", Mm(SolveRearAtShockStroke(L, 0.06).ShockStrokeM), 60.0 - 1.0e-6, 60.0 + 1.0e-6, "mm", "inverse solve");

	// The contested 312 mm figure: what would the same parts need?
	B.Section("if the travel were 312 mm (Yamaha USA, the 2025-26 figure): same relay arm, rod and shock, top mount re-solved");
	FSwingarmSpec Arm312 = Arm;
	Arm312.RearWheelTravelM = 312.0 * KMmToM;
	const FRearLinkage L312 = BuildRearLinkage(Arm312, Spec);
	PrintPoints(B, L312);
	const FRearState End312 = SolveRearAtWheelTravel(L312, Arm312.RearWheelTravelM);
	B.Printf("  LR top %.3f | 50 %.3f | 150 %.3f | 250 %.3f | bottom %.3f;  rise %.1f %%;  transmission angle at bottom %.1f deg;  toggle at %.1f mm",
		SolveRearAtRotation(L312, 0.0).LeverageRatio, SolveRearAtWheelTravel(L312, 0.05).LeverageRatio, SolveRearAtWheelTravel(L312, 0.15).LeverageRatio,
		SolveRearAtWheelTravel(L312, 0.25).LeverageRatio, End312.LeverageRatio, RaceTechRiseInRatePercent(L312), Deg(End312.TransmissionAngleRad), Mm(ToggleTravelM(L312)));
	B.Printf("  or, keeping the 295 mm top mount, a shock stroke of %.1f mm (it is %.1f), with LR %.3f and a %.1f deg transmission angle at 312 mm.",
		Mm(SolveRearAtWheelTravel(L, Arm312.RearWheelTravelM).ShockStrokeM), Mm(Spec.ShockStrokeM),
		SolveRearAtWheelTravel(L, Arm312.RearWheelTravelM).LeverageRatio, Deg(SolveRearAtWheelTravel(L, Arm312.RearWheelTravelM).TransmissionAngleRad));
	B.Printf("  i.e. the top mount %.0f mm further forward and %.0f mm lower, and the shock leaning %.0f deg more.",
		Mm(L312.T.X - L.T.X), Mm(L.T.Z - L312.T.Z),
		Deg(std::atan2(L312.T.X - L312.S0.X, L312.T.Z - L312.S0.Z) - std::atan2(L.T.X - L.S0.X, L.T.Z - L.S0.Z)));

	// How much the answer moves with the photo's resolution (1.5 px = 3.7 mm)
	B.Section("sensitivity: each photo point moved by 3.7 mm (1.5 px), top mount re-solved");
	B.Printf("  moved              LR top  LR bottom  rise %%  transm. bottom  T (x, z) mm");
	struct FMove { const char* Name; int Which; double Dx; double Dz; };
	const double D = 3.7 * KMmToM;
	const FMove Moves[] = {
		{ "nominal", -1, 0, 0 }, { "R aft", 0, -D, 0 }, { "R fwd", 0, D, 0 }, { "R up", 0, 0, D }, { "R down", 0, 0, -D },
		{ "S aft", 1, -D, 0 }, { "S fwd", 1, D, 0 }, { "S up", 1, 0, D }, { "S down", 1, 0, -D },
		{ "F aft", 2, -D, 0 }, { "F fwd", 2, D, 0 }, { "F up", 2, 0, D }, { "F down", 2, 0, -D } };
	for (const FMove& M : Moves)
	{
		FRearLinkageSpec P = Spec;
		FVec2* Target = M.Which == 0 ? &P.RelayPivotOnSwingarm : (M.Which == 1 ? &P.ShockEyeOnRelay : (M.Which == 2 ? &P.RodFrameMount : nullptr));
		if (Target)
		{
			*Target = *Target + FVec2(M.Dx, M.Dz);
			if (M.Which == 2)
			{
				P.RodPinOnRelay = P.RodPinOnRelay + FVec2(M.Dx, M.Dz);   // the rod moves with its mount
			}
		}
		const FRearLinkage LP = BuildRearLinkage(Arm, P);
		const FRearState EP = SolveRearAtWheelTravel(LP, Arm.RearWheelTravelM);
		if (!LP.bShockTopSolved || !EP.bValid)
		{
			B.Printf("  %-17s  locks before full travel", M.Name);
			continue;
		}
		B.Printf("  %-17s  %5.3f   %5.3f     %5.1f    %6.1f        (%6.1f, %6.1f)", M.Name, SolveRearAtRotation(LP, 0.0).LeverageRatio,
			EP.LeverageRatio, RaceTechRiseInRatePercent(LP), Deg(EP.TransmissionAngleRad), Mm(LP.T.X), Mm(LP.T.Z));
	}
}
