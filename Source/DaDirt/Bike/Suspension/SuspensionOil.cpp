// SuspensionOil.cpp — oil properties (ASTM D341) and the restriction flow law.
// See SuspensionOil.h and docs/bike/Suspension.md sections 2-3.

#include "Bike/Suspension/SuspensionOil.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension::OilDetail
{
	// ASTM D341-09: Z = nu + 0.7 + exp(-1.47 - 1.84 nu - 0.51 nu^2), nu in cSt; the
	// exponential term matters only below ~2 cSt and keeps the line exact there.
	double WaltherZ(double NuCst)
	{
		return NuCst + 0.7 + std::exp(-1.47 - 1.84 * NuCst - 0.51 * NuCst * NuCst);
	}

	double WaltherNu(double Z)
	{
		const double U = Z - 0.7;
		return U - std::exp(-0.7487 - 3.295 * U + 0.6119 * U * U - 0.3193 * U * U * U);
	}
}

namespace DaBike::Suspension
{
	void FOil::Derive()
	{
		using namespace OilDetail;
		const double T1 = CelsiusToK(40.0);
		const double T2 = CelsiusToK(100.0);
		const double LL1 = std::log10(std::log10(WaltherZ(Spec.Viscosity40cSt)));
		const double LL2 = std::log10(std::log10(WaltherZ(Spec.Viscosity100cSt)));
		WaltherB = (LL1 - LL2) / (std::log10(T2) - std::log10(T1));
		WaltherA = LL1 + WaltherB * std::log10(T1);
	}

	double FOil::KinematicViscosityAt(double TempK) const
	{
		const double LL = WaltherA - WaltherB * std::log10(TempK);
		const double Z = std::pow(10.0, std::pow(10.0, LL));
		return OilDetail::WaltherNu(Z) * 1.0e-6;     // cSt -> m^2/s
	}

	double FOil::DensityAt(double TempK) const
	{
		return Spec.Density15KgM3 / (1.0 + Spec.ThermalExpansionPerK * (TempK - CelsiusToK(15.0)));
	}

	FOilProps FOil::PropsAt(double TempK) const
	{
		FOilProps P;
		P.DensityKgM3 = DensityAt(TempK);
		P.KinematicViscosityM2s = KinematicViscosityAt(TempK);
		P.DynamicViscosityPas = P.KinematicViscosityM2s * P.DensityKgM3;
		return P;
	}

	double FFlowLaw::FlowFor(double PressurePa) const
	{
		if (bClosed || !(PressurePa > 0.0))
		{
			return 0.0;
		}
		// Q = 2 dp / (Lin + sqrt(Lin^2 + 4 Quad dp)): the positive root, exact in both limits.
		return 2.0 * PressurePa / (LinearPaSPerM3 + std::sqrt(LinearPaSPerM3 * LinearPaSPerM3 + 4.0 * QuadPaS2PerM6 * PressurePa));
	}

	FFlowLaw RestrictionLaw(const FRestriction& Hole, const FOilProps& Oil)
	{
		FFlowLaw L;
		if (!(Hole.AreaM2 > 0.0) || !(Hole.HydraulicDiameterM > 0.0))
		{
			return L;                                 // closed
		}
		L.bClosed = false;
		const double A = Hole.AreaM2;
		const double Dh = Hole.HydraulicDiameterM;
		const double Mu = Oil.DynamicViscosityPas;
		// Viscous: fully developed duct flow over the length, dp = (Po/2) mu L V / Dh^2,
		// plus the laminar orifice entry Cd = delta sqrt(Re), dp = mu Q / (2 delta^2 Dh A).
		L.LinearPaSPerM3 = Mu * (Hole.PoiseuilleNumber * Hole.LengthM / (2.0 * Dh * Dh * A)
			+ 1.0 / (2.0 * Square(KLaminarOrificeDelta) * Dh * A));
		// Inertial: dp = rho Q^2 / (2 Cd^2 A^2).
		L.QuadPaS2PerM6 = Oil.DensityKgM3 / (2.0 * Square(Hole.DischargeCoeff) * A * A);
		return L;
	}

	FFlowLaw SeriesLaw(const FFlowLaw& L1, const FFlowLaw& L2)
	{
		FFlowLaw L;
		if (L1.bClosed || L2.bClosed)
		{
			return L;
		}
		L.bClosed = false;
		L.LinearPaSPerM3 = L1.LinearPaSPerM3 + L2.LinearPaSPerM3;
		L.QuadPaS2PerM6 = L1.QuadPaS2PerM6 + L2.QuadPaS2PerM6;
		return L;
	}

	FRestriction RoundHoles(int Count, double DiameterM, double LengthM, double Cd)
	{
		FRestriction R;
		R.AreaM2 = Count * 0.25 * KPi * DiameterM * DiameterM;
		R.HydraulicDiameterM = DiameterM;
		R.LengthM = LengthM;
		R.PoiseuilleNumber = KPoiseuilleRound;
		R.DischargeCoeff = Cd;
		return R;
	}

	FRestriction SlotGap(double PerimeterM, double GapM, double LandWidthM, double Cd)
	{
		FRestriction R;
		if (!(GapM > 0.0))
		{
			return R;
		}
		R.AreaM2 = PerimeterM * GapM;
		R.HydraulicDiameterM = 2.0 * GapM;
		R.LengthM = LandWidthM;
		R.PoiseuilleNumber = KPoiseuilleSlot;
		R.DischargeCoeff = Cd;
		return R;
	}
}

DABIKE_BENCH(SuspOil, "suspoil", "suspension oil viscosity vs temperature (ASTM D341) and the orifice law")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;

	FOil Oil;
	Oil.Derive();
	B.Section(Oil.Spec.Name);
	B.Printf("  %8s %12s %12s %12s", "T C", "nu cSt", "rho kg/m3", "mu mPa s");
	for (int C = -10; C <= 130; C += 10)
	{
		const FOilProps P = Oil.PropsAt(CelsiusToK(C));
		B.Printf("  %8d %12.2f %12.1f %12.2f", C, P.KinematicViscosityM2s * 1e6, P.DensityKgM3, P.DynamicViscosityPas * 1e3);
	}
	B.Check("viscosity at 40 C", Oil.KinematicViscosityAt(CelsiusToK(40.0)) * 1e6, 15.59, 15.61, "cSt", "data-sheet point the line passes through");
	B.Check("viscosity at 100 C", Oil.KinematicViscosityAt(CelsiusToK(100.0)) * 1e6, 3.449, 3.451, "cSt", "data-sheet point");
	// Fade: how much thinner the oil is hot than cold. Schickhofer et al. 2023 (Table 3) model
	// their motocross damper oil as mu ~ exp(3717 K / T): mu(20 C) / mu(60 C) = 4.6.
	const double Ratio = Oil.PropsAt(CelsiusToK(20.0)).DynamicViscosityPas / Oil.PropsAt(CelsiusToK(60.0)).DynamicViscosityPas;
	B.Check("dynamic viscosity 20 C / 60 C", Ratio, 3.9, 5.3, "", "Schickhofer 2023 damper oil law gives 4.6 (+-15 %)");

	B.Section("the restriction law: laminar and turbulent limits");
	const FOilProps P = Oil.PropsAt(CelsiusToK(40.0));
	const FRestriction Hole = RoundHoles(1, 1.0e-3, 0.0, KSharpEdgeCd);
	const FFlowLaw L = RestrictionLaw(Hole, P);
	B.Printf("  1.0 mm sharp hole, oil at 40 C:");
	B.Printf("  %12s %12s %10s %10s", "dp kPa", "Q cm3/s", "Re", "Cd");
	double CdLow = 0.0, ReLow = 0.0, CdHigh = 0.0;
	for (double Dp = 1.0e-4; Dp <= 1.0e8; Dp *= 10.0)
	{
		const double Q = L.FlowFor(Dp);
		const double V = Q / Hole.AreaM2;
		const double Re = V * Hole.HydraulicDiameterM / P.KinematicViscosityM2s;
		const double Cd = Q / (Hole.AreaM2 * std::sqrt(2.0 * Dp / P.DensityKgM3));
		if (Dp < 2.0e-4)
		{
			CdLow = Cd;
			ReLow = Re;
		}
		CdHigh = Cd;
		B.Printf("  %12.3g %12.4g %10.3g %10.4f", Dp * 1e-3, Q * 1e6, Re, Cd);
	}
	B.Check("laminar limit: Cd / (delta sqrt Re)", CdLow / (KLaminarOrificeDelta * std::sqrt(ReLow)), 0.99, 1.01, "", "Merritt 1967: Cd = 0.2 sqrt(Re) at low Re");
	B.Check("turbulent limit: Cd", CdHigh, 0.995 * KSharpEdgeCd, KSharpEdgeCd, "", "sharp-edged orifice 0.611");
	B.Check("pressure(flow(dp)) round trip", L.PressureFor(L.FlowFor(1.234e5)), 1.234e5 * (1 - 1e-12), 1.234e5 * (1 + 1e-12), "Pa", "the law and its inverse");
}
