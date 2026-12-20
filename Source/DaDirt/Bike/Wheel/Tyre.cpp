// Tyre.cpp — the tyre's structure: crown geometry, carcass spring, mass. Engine-free.
// docs/bike/Wheel.md section 5.

#include "Bike/Wheel/Tyre.h"

#include <algorithm>
#include <cstdio>

namespace DaBike::Wheel
{
	namespace TyreDetail
	{
		/** Mass and inertia of a layer of rubber of thickness H whose OUTER
		 *  surface is the crown arc of radius Rc about the crown centre (radius
		 *  Rcc from the axle), from crown angle -Theta to +Theta: Pappus volume
		 *  elements 2 pi rho dA, integrated numerically. Fill is the share of
		 *  the layer that is rubber (the land ratio for knobs). */
		struct FLayerMass
		{
			double MassKg = 0.0;
			double PolarKgM2 = 0.0;
			double DiametralKgM2 = 0.0;
		};

		FLayerMass CrownLayer(double Rcc, double OuterArcRadiusM, double ThicknessM, double ThetaRad, double Fill, double Density)
		{
			FLayerMass Out;
			const int Steps = 64;
			const double Rm = OuterArcRadiusM - 0.5 * ThicknessM;   // mid-layer arc radius
			const double DTheta = 2.0 * ThetaRad / Steps;
			for (int I = 0; I < Steps; ++I)
			{
				const double Th = -ThetaRad + (I + 0.5) * DTheta;
				const double Rho = Rcc + Rm * std::cos(Th);          // distance from the axle
				const double Y = Rm * std::sin(Th);                  // axial position
				const double Dm = Density * Fill * 2.0 * KPi * Rho * ThicknessM * Rm * DTheta;
				Out.MassKg += Dm;
				Out.PolarKgM2 += Dm * Rho * Rho;
				Out.DiametralKgM2 += Dm * (0.5 * Rho * Rho + Y * Y);
			}
			return Out;
		}

		/** A thin shell of total mass M along a path in the (rho, y) half-plane,
		 *  swept round the axle, mass per area uniform: weights 2 pi rho ds. */
		FLayerMass ShellAlongPath(const double* Rho, const double* Y, int Points, double MassKg)
		{
			FLayerMass Out;
			double WSum = 0.0, P = 0.0, Dm = 0.0;
			for (int I = 0; I + 1 < Points; ++I)
			{
				const double Ds = std::sqrt(Square(Rho[I + 1] - Rho[I]) + Square(Y[I + 1] - Y[I]));
				const double Rm = 0.5 * (Rho[I] + Rho[I + 1]);
				const double Ym = 0.5 * (Y[I] + Y[I + 1]);
				const double W = Rm * Ds;
				WSum += W;
				P += W * Rm * Rm;
				Dm += W * (0.5 * Rm * Rm + Ym * Ym);
			}
			if (WSum > 0.0)
			{
				Out.MassKg = MassKg;
				Out.PolarKgM2 = MassKg * P / WSum;
				Out.DiametralKgM2 = MassKg * Dm / WSum;
			}
			return Out;
		}
	}

	FTyreSpec RearTyreSpec()
	{
		return FTyreSpec{};
	}

	FTyreSpec FrontTyreSpec()
	{
		FTyreSpec S;
		S.NominalSectionWidthM = 0.080;                 // 80/100-21 51M [manual, OSM 2027 p. 2-5]
		S.AspectRatio = 1.00;
		S.BeadSeatDiameterM = 21.0 * KInchToM;          // [catalogue: ETRTO]
		S.OuterDiameterM = 21.0 * KInchToM + 2.0 * 1.00 * 0.080;   // 693.4 mm, size code [manual; SP6b]
		S.MakerListedOuterDiameterM = 27.95 * KInchToM;  // [catalogue: Dunlop MX34 80/100-21 51M, 27.95 in]
		S.MakerListedWidthM = 3.58 * KInchToM;          // [catalogue: Dunlop MX34, 3.58 in]
		S.TreadHalfWidthM = 0.038;                      // [docs/SoilPhysics.md 6b, as ADirtWheel's front preset]
		S.CrownDropM = 0.030;                           // [catalogue: US 7,874,330 range 30-40 mm; ADirtWheel front 30]
		S.KnobHeightM = 0.013;                          // [SP6b: fronts 12-13 mm]
		S.MakerListedTreadDepthM = (17.0 / 32.0) * KInchToM;   // [catalogue: Dunlop MX34 80/100-21, 17/32 in = 13.5 mm]
		S.LandRatio = 0.22;                             // [catalogue: patent range 10-30 %; ADirtWheel front 0.22]
		S.KnobWidthM = 0.016;                           // [typical, confirm: measure an MX33F block]
		S.PressurePa = 100.0e3;                         // [manual, OSM 2027 p. 2-5]
		S.DirtTestPressurePa = 90.0e3;                  // 13 psi [SP6b, as ADirtWheel's front preset]
		S.MassKg = 8.35 * 0.45359237;                   // 3.79 kg [catalogue: Dunlop MX34 80/100-21 8.35 lb, docs/SoilPhysics.md 6b]
		S.TubeMassKg = 0.80;                            // [typical, confirm: standard 21 in MX tube 0.7-0.9 kg]
		return S;
	}

	FTyreDerived DeriveTyre(const FTyreSpec& Spec, double RimFlangeHeightM, double RimInnerWidthM)
	{
		FTyreDerived T;
		T.Spec = Spec;
		T.OuterRadiusM = 0.5 * Spec.OuterDiameterM;
		T.SizeCodeOuterDiameterM = Spec.BeadSeatDiameterM + 2.0 * Spec.NominalSectionWidthM * Spec.AspectRatio;
		const double Rbs = 0.5 * Spec.BeadSeatDiameterM;
		T.SectionHeightM = T.OuterRadiusM - Rbs;

		// The crown: a circular arc through the centre and both tread edges,
		// chord half-width w and sagitta d: r_c = (w^2 + d^2) / 2d.
		const double W = Spec.TreadHalfWidthM;
		const double D = Clamp(Spec.CrownDropM, 1.0e-4, W);
		T.CrownRadiusM = (W * W + D * D) / (2.0 * D);
		T.TreadEdgeAngleRad = std::asin(Clamp(W / T.CrownRadiusM, 0.0, 1.0));

		// The rim strikes the ground through the tyre when the flattening has
		// used up the section above the flange, less what cannot be squashed:
		// knobs, undertread, carcass and two walls of tube.
		const double Solid = Spec.KnobHeightM + Spec.UndertreadM + Spec.CarcassThicknessM + 2.0 * Spec.TubeWallM;
		T.MaxDeflectionM = std::max(T.SectionHeightM - RimFlangeHeightM - Solid, 0.0);
		T.StiffnessNPerM = 2.0 * KPi * Spec.PressurePa * std::sqrt(T.OuterRadiusM * T.CrownRadiusM) + Spec.StructuralStiffnessNPerM;

		// Mass: knobs and undertread from the crown geometry and rubber density,
		// the carcass (plies, sidewalls, beads) is what is left of the published mass.
		const double Rcc = T.OuterRadiusM - T.CrownRadiusM;          // crown centre's distance from the axle
		const TyreDetail::FLayerMass Knobs = TyreDetail::CrownLayer(Rcc, T.CrownRadiusM, Spec.KnobHeightM, T.TreadEdgeAngleRad, Spec.LandRatio, Spec.RubberDensityKgPerM3);
		const TyreDetail::FLayerMass Under = TyreDetail::CrownLayer(Rcc, T.CrownRadiusM - Spec.KnobHeightM, Spec.UndertreadM, T.TreadEdgeAngleRad, 1.0, Spec.RubberDensityKgPerM3);
		T.KnobMassKg = Knobs.MassKg;
		T.UndertreadMassKg = Under.MassKg;
		T.CarcassMassKg = std::max(Spec.MassKg - Knobs.MassKg - Under.MassKg, 0.0);

		// Carcass path: from the bead (on the rim's bead seat, half the rim
		// width out) straight up the sidewall to the tread edge, then over the
		// crown. The real sidewall bulges outward; a straight line puts its mass
		// a few mm nearer the axle, well inside the other uncertainties.
		const double Rc = T.CrownRadiusM - Spec.KnobHeightM - Spec.UndertreadM - 0.5 * Spec.CarcassThicknessM;
		constexpr int CrownPts = 33;
		double PRho[CrownPts + 2];
		double PY[CrownPts + 2];
		const double YBead = 0.5 * RimInnerWidthM;
		PRho[0] = Rbs;
		PY[0] = -YBead;
		for (int I = 0; I < CrownPts; ++I)
		{
			const double Th = -T.TreadEdgeAngleRad + 2.0 * T.TreadEdgeAngleRad * I / (CrownPts - 1);
			PRho[I + 1] = Rcc + Rc * std::cos(Th);
			PY[I + 1] = Rc * std::sin(Th);
		}
		PRho[CrownPts + 1] = Rbs;
		PY[CrownPts + 1] = YBead;
		const TyreDetail::FLayerMass Carcass = TyreDetail::ShellAlongPath(PRho, PY, CrownPts + 2, T.CarcassMassKg);

		// Tube: a thin toroidal shell filling the cavity from the rim well to
		// the inside of the crown: I_axis = m (Rt^2 + 3 a^2 / 2), I_diam = m (Rt^2 / 2 + 5 a^2 / 4).
		const double CavityTop = Rcc + Rc - 0.5 * Spec.CarcassThicknessM;
		const double A = 0.5 * std::max(CavityTop - Rbs, 0.0);
		const double Rt = Rbs + A;
		T.TubePolarInertiaKgM2 = Spec.TubeMassKg * (Rt * Rt + 1.5 * A * A);
		T.TubeDiametralInertiaKgM2 = Spec.TubeMassKg * (0.5 * Rt * Rt + 1.25 * A * A);

		T.PolarInertiaKgM2 = Knobs.PolarKgM2 + Under.PolarKgM2 + Carcass.PolarKgM2 + T.TubePolarInertiaKgM2;
		T.DiametralInertiaKgM2 = Knobs.DiametralKgM2 + Under.DiametralKgM2 + Carcass.DiametralKgM2 + T.TubeDiametralInertiaKgM2;
		return T;
	}

	double RollingRadiusAtLeanM(const FTyreDerived& T, double LeanRad)
	{
		const double Phi = std::min(std::fabs(LeanRad), T.TreadEdgeAngleRad);
		return T.OuterRadiusM - T.CrownRadiusM * (1.0 - std::cos(Phi));
	}

	double ContactOffsetAtLeanM(const FTyreDerived& T, double LeanRad)
	{
		const double Phi = std::min(std::fabs(LeanRad), T.TreadEdgeAngleRad);
		return (LeanRad < 0.0 ? -1.0 : 1.0) * T.CrownRadiusM * std::sin(Phi);
	}

	double AxleHeightAtLeanM(const FTyreDerived& T, double LeanRad)
	{
		const double Phi = std::fabs(LeanRad);
		if (Phi <= T.TreadEdgeAngleRad)
		{
			return (T.OuterRadiusM - T.CrownRadiusM) * std::cos(Phi) + T.CrownRadiusM;
		}
		// Past the tread edge the tyre stands on the edge itself: a point at
		// distance rho_e from the axle and w along it.
		const double RhoE = RollingRadiusAtLeanM(T, T.TreadEdgeAngleRad);
		return RhoE * std::cos(Phi) + T.Spec.TreadHalfWidthM * std::sin(Phi);
	}

	double CarcassStiffnessNPerM(const FTyreDerived& T, double PressurePa, double LeanRad)
	{
		const double Rho = RollingRadiusAtLeanM(T, LeanRad);
		return 2.0 * KPi * PressurePa * std::sqrt(Rho * T.CrownRadiusM) + T.Spec.StructuralStiffnessNPerM;
	}

	double CarcassDampingNsPerM(const FTyreDerived& T, double PressurePa, double OmegaRadS)
	{
		return OmegaRadS > 0.0 ? T.Spec.LossFactor * CarcassStiffnessNPerM(T, PressurePa, 0.0) / OmegaRadS : 0.0;
	}

	FTyreRadialForce CarcassForce(const FTyreDerived& T, double PressurePa, double LeanRad, double DeflectionM, double DeflectionRateMs, double DampingNsPerM)
	{
		FTyreRadialForce F;
		if (DeflectionM <= 0.0)
		{
			return F;
		}
		F.SpringN = CarcassStiffnessNPerM(T, PressurePa, LeanRad) * DeflectionM;
		F.DampingN = DampingNsPerM * DeflectionRateMs;
		if (DeflectionM > T.MaxDeflectionM)
		{
			F.bRimStrike = true;
			F.RimStrikeN = T.RimStrikeStiffnessNPerM * (DeflectionM - T.MaxDeflectionM);
		}
		F.TotalN = std::max(F.SpringN + F.DampingN + F.RimStrikeN, 0.0);
		return F;
	}

	FTyreLoaded TyreUnderLoad(const FTyreDerived& T, double PressurePa, double LeanRad, double LoadN)
	{
		FTyreLoaded L;
		const double K = CarcassStiffnessNPerM(T, PressurePa, LeanRad);
		double D = LoadN / K;
		if (D > T.MaxDeflectionM && T.RimStrikeStiffnessNPerM > 0.0)
		{
			D = T.MaxDeflectionM + (LoadN - K * T.MaxDeflectionM) / (K + T.RimStrikeStiffnessNPerM);
		}
		L.DeflectionM = D;
		const double Rho = RollingRadiusAtLeanM(T, LeanRad);
		L.ContactLengthM = 2.0 * std::sqrt(2.0 * Rho * D);
		const double HalfW = std::sqrt(2.0 * T.CrownRadiusM * D);
		const double Offset = std::fabs(ContactOffsetAtLeanM(T, LeanRad));
		const double Outer = std::min(HalfW, std::max(T.Spec.TreadHalfWidthM - Offset, 0.0));   // toward the tread edge
		const double Inner = std::min(HalfW, T.Spec.TreadHalfWidthM + Offset);                  // back toward the centre
		L.ContactWidthM = Outer + Inner;
		L.LoadedRadiusM = AxleHeightAtLeanM(T, LeanRad) - D;
		// Pacejka (Tire and Vehicle Dynamics, 3rd ed., 1.2): r_e ~ r_free - d / 3
		// for a belted radial; a bias tyre's crown stretches more and sits nearer
		// the loaded radius. [confirm by a roll-out test]
		L.EffectiveRollingRadiusM = Rho - D / 3.0;
		L.PatchHalfAngleRad = std::asin(Clamp(0.5 * L.ContactLengthM / Rho, 0.0, 1.0));
		return L;
	}

	FTyreTread TreadForMud(const FTyreDerived& T)
	{
		FTyreTread N;
		N.RadiusM = T.OuterRadiusM;
		N.TreadWidthM = 2.0 * T.Spec.TreadHalfWidthM;
		N.KnobHeightM = T.Spec.KnobHeightM;
		N.LandRatio = T.Spec.LandRatio;
		N.KnobWidthM = T.Spec.KnobWidthM;
		return N;
	}

	double EffectiveKnobHeightM(const FTyreDerived& T, const FTyreMud& Mud)
	{
		return Mud.EffectiveKnobHeightM >= 0.0 ? std::min(Mud.EffectiveKnobHeightM, T.Spec.KnobHeightM) : T.Spec.KnobHeightM;
	}
}

// ===========================================================================
// Bench: the tyre as a structure
// ===========================================================================

#include "Bike/Wheel/WheelAssembly.h"

DABIKE_BENCH(WheelTyre, "tyre", "tyre structure: size, crown and lean geometry, carcass spring at three pressures, mass, against ADirtWheel")
{
	using namespace DaBike;
	using namespace DaBike::Wheel;
	const FBikeReference Bike;
	double OffsetAt45[2] = {};

	for (int Which = 0; Which < 2; ++Which)
	{
		const bool bFront = Which == 0;
		const FWheelSpec W = bFront ? FrontWheelSpec(Bike) : RearWheelSpec(Bike);
		const FTyreSpec& S = W.Tyre;
		const FTyreDerived T = DeriveTyre(S, W.Structure.Rim.FlangeHeightM, W.Structure.Rim.InnerWidthM);
		const char* Tag = bFront ? "front" : "rear";
		char Name[96];

		B.Section(bFront ? "front 80/100-21 51M (Dunlop MX33F): size and crown" : "rear 110/90-19 62M (Dunlop MX33): size and crown");
		B.Printf("  outside diameter %.1f mm (size code); Dunlop lists the MX34 at %.1f mm, %.1f mm wide over the shoulder knobs",
			S.OuterDiameterM * 1000.0, S.MakerListedOuterDiameterM * 1000.0, S.MakerListedWidthM * 1000.0);
		B.Printf("  section height %.1f mm; tread %.0f mm across, crown drop %.0f mm -> crown radius r_c = %.1f mm; tread edge reached at %.1f deg lean",
			T.SectionHeightM * 1000.0, 2000.0 * S.TreadHalfWidthM, S.CrownDropM * 1000.0, T.CrownRadiusM * 1000.0, T.TreadEdgeAngleRad / KDegToRad);
		B.Printf("  knobs %.1f mm (Dunlop full tread depth %.1f mm), land ratio %.2f, block %.0f mm; flattening before the rim strikes %.1f mm",
			S.KnobHeightM * 1000.0, S.MakerListedTreadDepthM * 1000.0, S.LandRatio, S.KnobWidthM * 1000.0, T.MaxDeflectionM * 1000.0);
		std::snprintf(Name, sizeof(Name), "%s: Dunlop's listed diameter - size code", Tag);
		B.Check(Name, (S.MakerListedOuterDiameterM - T.SizeCodeOuterDiameterM) * 1000.0, 0.0, 2000.0 * S.KnobHeightM, "mm",
			"a knobby's listed diameter is the carcass size plus some of the knobs (0 .. 2 knob heights)");
		std::snprintf(Name, sizeof(Name), "%s: knob height vs Dunlop tread depth", Tag);
		B.Check(Name, (S.KnobHeightM - S.MakerListedTreadDepthM) * 1000.0, -1.5, 1.5, "mm", "Dunlop MX34 size table (MX33's successor)");
		std::snprintf(Name, sizeof(Name), "%s: crown drop", Tag);
		B.Check(Name, S.CrownDropM * 1000.0, 30.0, 40.0, "mm", "US 7,874,330: 'from 30 to 40 mm'");

		B.Printf("  lean    contact moves   rolling radius   axle height   carcass k (%.0f kPa)", S.PressurePa * 1.0e-3);
		const double Leans[7] = { 0.0, 10.0, 20.0, 30.0, 45.0, 55.0, 65.0 };
		for (double Deg : Leans)
		{
			const double Phi = Deg * KDegToRad;
			B.Printf("  %4.0f    %6.1f mm       %6.1f mm (-%4.1f)  %6.1f mm    %5.1f kN/m%s", Deg, ContactOffsetAtLeanM(T, Phi) * 1000.0,
				RollingRadiusAtLeanM(T, Phi) * 1000.0, (T.OuterRadiusM - RollingRadiusAtLeanM(T, Phi)) * 1000.0, AxleHeightAtLeanM(T, Phi) * 1000.0,
				CarcassStiffnessNPerM(T, S.PressurePa, Phi) * 1.0e-3, Phi > T.TreadEdgeAngleRad ? "  (past the tread edge)" : "");
		}
		OffsetAt45[Which] = ContactOffsetAtLeanM(T, 45.0 * KDegToRad);

		B.Section(bFront ? "front: carcass spring at three pressures" : "rear: carcass spring at three pressures");
		B.Printf("  static load %.0f N", W.StaticLoadN);
		B.Printf("  pressure                     k kN/m   deflection   patch L x W mm    loaded r    rolling r_e");
		const double Pressures[4] = { 70.0e3, S.DirtTestPressurePa, S.PressurePa, 120.0e3 };
		const char* PLabel[4] = { "mud/sand (OSM 10-1)", "SP6b (dirt tests)", "standard (OSM 2-5)", "hard ground (OSM 10-1)" };
		for (int I = 0; I < 4; ++I)
		{
			const FTyreLoaded L = TyreUnderLoad(T, Pressures[I], 0.0, W.StaticLoadN);
			B.Printf("  %3.0f kPa %-22s %5.1f    %5.1f mm   %4.0f x %3.0f     %5.1f mm   %5.1f mm", Pressures[I] * 1.0e-3, PLabel[I],
				CarcassStiffnessNPerM(T, Pressures[I], 0.0) * 1.0e-3, L.DeflectionM * 1000.0, L.ContactLengthM * 1000.0, L.ContactWidthM * 1000.0,
				L.LoadedRadiusM * 1000.0, L.EffectiveRollingRadiusM * 1000.0);
		}
		// Cossalter's road tyre, 180 kN/m at about 2.3 bar, scaled to this pressure (docs/SoilPhysics.md 6b).
		const double Cossalter = 180.0e3 * S.PressurePa / 230.0e3;
		std::snprintf(Name, sizeof(Name), "%s: k / Cossalter road tyre scaled to pressure", Tag);
		B.Check(Name, T.StiffnessNPerM / Cossalter, 0.8, 1.4, "", "Cossalter, Motorcycle Dynamics: 180 kN/m at ~2.3 bar; membrane k is linear in p");
		const double Kd = CarcassStiffnessNPerM(T, S.PressurePa, 0.0);
		const double Mw = bFront ? 8.0 : 11.7;
		const double Omega = std::sqrt(Kd / Mw);
		B.Printf("  hysteresis: loss factor %.2f -> %.0f N s/m at the wheel-hop frequency %.1f Hz (wheel %.1f kg on the tyre), damping ratio %.3f",
			S.LossFactor, CarcassDampingNsPerM(T, S.PressurePa, Omega), Omega / (2.0 * KPi), Mw, 0.5 * S.LossFactor);
		B.Printf("  rim strike: past %.1f mm of flattening, i.e. %.0f N = %.1f g on this wheel at this pressure", T.MaxDeflectionM * 1000.0,
			Kd * T.MaxDeflectionM, Kd * T.MaxDeflectionM / W.StaticLoadN);
		B.Printf("  mass: knobs %.2f kg + undertread %.2f kg (from the crown geometry and %.0f kg/m3 rubber) + carcass/beads %.2f kg = %.2f kg; tube %.2f kg",
			T.KnobMassKg, T.UndertreadMassKg, S.RubberDensityKgPerM3, T.CarcassMassKg, S.MassKg, S.TubeMassKg);
		B.Printf("  spin inertia tyre + tube %.4f kg m2 (k = I / m R^2 = %.2f); about a diameter %.4f kg m2", T.PolarInertiaKgM2,
			T.PolarInertiaKgM2 / ((S.MassKg + S.TubeMassKg) * Square(T.OuterRadiusM)), T.DiametralInertiaKgM2);
		const FTyreTread Tr = TreadForMud(T);
		B.Printf("  for DirtMud::FTread: RadiusM %.4f, TreadWidthM %.4f, KnobHeightM %.4f, LandRatio %.2f, KnobWidthM %.3f",
			Tr.RadiusM, Tr.TreadWidthM, Tr.KnobHeightM, Tr.LandRatio, Tr.KnobWidthM);

		// The same formula as ADirtWheel::TyreStiffnessNPerM with ADirtWheel's own preset numbers.
		{
			const double DwOd = bFront ? 0.693 : 0.680;
			const double DwW = bFront ? 0.038 : 0.0525;
			const double DwD = bFront ? 0.030 : 0.035;
			const double DwP = (bFront ? 90.0 : 83.0) * 1000.0;
			const double DwR = 0.5 * DwOd;
			const double DwRc = (DwW * DwW + DwD * DwD) / (2.0 * DwD);
			const double DwK = 2.0 * KPi * DwP * std::sqrt(DwR * DwRc);
			FTyreSpec Same = S;
			Same.OuterDiameterM = DwOd;
			Same.TreadHalfWidthM = DwW;
			Same.CrownDropM = DwD;
			const FTyreDerived TS = DeriveTyre(Same, W.Structure.Rim.FlangeHeightM, W.Structure.Rim.InnerWidthM);
			const double DwMax = 0.7 * std::max(0.5 * (DwOd - 0.4826), 0.03);
			B.Printf("  ADirtWheel's %s preset: %.0f mm, r_c %.1f mm, %.0f kPa -> %.1f kN/m; this model with those inputs %.1f kN/m",
				Tag, DwOd * 1000.0, DwRc * 1000.0, DwP * 1.0e-3, DwK * 1.0e-3, CarcassStiffnessNPerM(TS, DwP, 0.0) * 1.0e-3);
			B.Printf("  ADirtWheel's rim-strike flattening 0.7 x (R - 241.3 mm) = %.1f mm%s; this model %.1f mm (section above the flange less what cannot squash)",
				DwMax * 1000.0, bFront ? " (it uses the 19 in rim for the front too)" : "", T.MaxDeflectionM * 1000.0);
			std::snprintf(Name, sizeof(Name), "%s: same spring as ADirtWheel on its inputs", Tag);
			B.Check(Name, CarcassStiffnessNPerM(TS, DwP, 0.0) / DwK, 0.9999, 1.0001, "", "ADirtWheel::TyreStiffnessNPerM, docs/SoilPhysics.md 6b");
		}
		if (!bFront)
		{
			// SoilPhysics 6b / BikeEngineering 3.1 quote 1.4 cm under 981 N at 12 psi and a 192 x 78 mm patch on hard ground.
			FTyreSpec Dw = S;
			Dw.OuterDiameterM = 0.680;
			const FTyreDerived TD = DeriveTyre(Dw, W.Structure.Rim.FlangeHeightM, W.Structure.Rim.InnerWidthM);
			const FTyreLoaded L = TyreUnderLoad(TD, 83.0e3, 0.0, 981.0);
			B.Check("rear: deflection under 981 N at 83 kPa", L.DeflectionM * 1000.0, 13.0, 15.0, "mm", "docs/SoilPhysics.md 6b: 1.4 cm");
			B.Check("rear: patch length", L.ContactLengthM * 1000.0, 185.0, 199.0, "mm", "docs/SoilPhysics.md 6b: 192 mm");
			B.Check("rear: patch width", L.ContactWidthM * 1000.0, 74.0, 82.0, "mm", "docs/SoilPhysics.md 6b: 78 mm");
		}
	}
	B.Section("lean: the two ends walk across their treads differently");
	B.Printf("  at 45 deg the contact has moved %.1f mm across the front tread and %.1f mm across the rear", OffsetAt45[0] * 1000.0, OffsetAt45[1] * 1000.0);
	B.Check("rear contact walks further than the front", OffsetAt45[1] / OffsetAt45[0], 1.05, 3.0, "",
		"BikeEngineering.md 3.1: the rear, with the bigger crown radius, walks further across its tread");
}
