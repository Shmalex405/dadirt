// SuspensionSprings.cpp — coil, air, air gap, bumper, friction.
// See SuspensionSprings.h and docs/bike/Suspension.md sections 1 and 7.

#include "Bike/Suspension/SuspensionSprings.h"
#include "Bike/Suspension/SuspensionOil.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension
{
	void FCoilSpring::Derive()
	{
		const double D = Spec.MeanCoilDiameterM;
		const double W = Spec.WireDiameterM;
		// k = G d^4 / (8 D^3 Na)  ->  Na
		ActiveCoils = Spec.ShearModulusPa * std::pow(W, 4) / (8.0 * D * D * D * Spec.RateNPerM);
		TotalCoils = ActiveCoils + Spec.InactiveCoils;
		PitchM = (Spec.FreeLengthM - 2.0 * W) / ActiveCoils;
		SolidLengthM = W * TotalCoils;
		BindDeflectionM = Spec.FreeLengthM - SolidLengthM;
		const double WireArea = 0.25 * KPi * W * W;
		MassKg = Spec.DensityKgM3 * WireArea * KPi * D * TotalCoils;
		const double ActiveMass = Spec.DensityKgM3 * WireArea * KPi * D * ActiveCoils;
		EffectiveMassKg = ActiveMass / 3.0;
		SurgeHz = 0.5 * std::sqrt(Spec.RateNPerM / ActiveMass);
		SpringIndex = D / W;
		WahlFactor = (4.0 * SpringIndex - 1.0) / (4.0 * SpringIndex - 4.0) + 0.615 / SpringIndex;
		UltimateStrengthPa = KCrSiUltimateAMPa / std::pow(W / KMmToM, KCrSiUltimateExponent) * 1.0e6;
		AllowableShearPa = KSpringAllowableFraction * UltimateStrengthPa;
		// Solid: the coils stack into a tube of mean diameter D and wall d.
		SolidStiffnessNPerM = KSpringSteelYoungPa * KPi * D * W / std::max(SolidLengthM, W);
	}

	double FCoilSpring::ForceAt(double DeflectionM) const
	{
		if (DeflectionM <= 0.0)
		{
			return 0.0;
		}
		if (DeflectionM <= BindDeflectionM)
		{
			return Spec.RateNPerM * DeflectionM;
		}
		return Spec.RateNPerM * BindDeflectionM + SolidStiffnessNPerM * (DeflectionM - BindDeflectionM);
	}

	double FCoilSpring::ShearStressAt(double DeflectionM) const
	{
		const double F = Spec.RateNPerM * std::min(std::max(DeflectionM, 0.0), BindDeflectionM);
		return WahlFactor * 8.0 * F * Spec.MeanCoilDiameterM / (KPi * std::pow(Spec.WireDiameterM, 3));
	}

	FAirSpringForce AirSpringForce(const FAirSpringSpec& Spec, double TravelM, double GasTempK)
	{
		FAirSpringForce Out;
		const double Ap = 0.25 * KPi * Spec.PistonDiameterM * Spec.PistonDiameterM;
		const double An = Ap - 0.25 * KPi * Spec.ShaftDiameterM * Spec.ShaftDiameterM;
		const double P0 = Spec.ChargePressurePa + KAtmPa;
		const double TempRatio = GasTempK / Spec.ChargeTempK;
		const double N = Spec.PolytropicIndex;
		const auto MainV = [&](double X) { return Spec.MainVolumeM3 - Ap * X; };
		const auto NegV = [&](double X) { return Spec.NegativeVolumeM3 + An * X; };
		const double V0 = MainV(0.0) + NegV(0.0);
		if (TravelM <= Spec.BalancePortTravelM)
		{
			// Port open: one gas volume.
			const double P = PolytropicPressure(P0, V0, MainV(TravelM) + NegV(TravelM), N, TempRatio);
			Out.MainPa = P;
			Out.NegativePa = P;
		}
		else
		{
			// Sealed at the port: each chamber from the common state there.
			const double Xp = Spec.BalancePortTravelM;
			const double Pp = PolytropicPressure(P0, V0, MainV(Xp) + NegV(Xp), N, TempRatio);
			Out.MainPa = Pp * std::pow(MainV(Xp) / std::max(MainV(TravelM), 1.0e-12), N);
			Out.NegativePa = Pp * std::pow(NegV(Xp) / NegV(TravelM), N);
		}
		Out.ForceN = (Out.MainPa - KAtmPa) * Ap - (Out.NegativePa - KAtmPa) * An;
		return Out;
	}

	double AirGapVolumeAtTopOut(const FAirGapSpec& Spec, double OilTempK)
	{
		const double Oil = Spec.OilVolumeM3 * (1.0 + Spec.OilExpansionPerK * (OilTempK - Spec.FillTempK));
		return Spec.SealedFreeVolumeM3 - Oil;
	}

	FAirGapForce AirGapForce(const FAirGapSpec& Spec, double TravelM, double OilTempK)
	{
		FAirGapForce Out;
		const double Asw = 0.25 * KPi * Spec.SweptDiameterM * Spec.SweptDiameterM;
		// The charge: sealed at full extension at the fill temperature and 1 atm, with the
		// cold oil volume. Warm it to the oil's temperature, then compress by the travel.
		const double VFill = Spec.SealedFreeVolumeM3 - Spec.OilVolumeM3;
		const double VTop = AirGapVolumeAtTopOut(Spec, OilTempK);
		Out.AirVolumeM3 = VTop - Asw * std::max(0.0, TravelM);
		if (!(Out.AirVolumeM3 > 0.0) || !(VFill > 0.0))
		{
			Out.bHydraulicLock = true;
			Out.AirVolumeM3 = std::max(Out.AirVolumeM3, 0.0);
			Out.PressurePa = 1.0e9;
			Out.ForceN = (Out.PressurePa - KAtmPa) * Asw;
			return Out;
		}
		// Heating at constant volume is p ~ T; the oil's swelling and the stroke are
		// both volume changes, taken polytropically from the fill state.
		Out.PressurePa = PolytropicPressure(KAtmPa, VFill, Out.AirVolumeM3, Spec.PolytropicIndex, OilTempK / Spec.FillTempK);
		Out.ForceN = (Out.PressurePa - KAtmPa) * Asw;
		return Out;
	}

	double ShoreAToYoungPa(double ShoreA)
	{
		return 0.0981 * (56.0 + 7.62336 * ShoreA) / (0.137505 * (254.0 - 2.54 * ShoreA)) * 1.0e6;
	}

	void FBumper::Derive()
	{
		YoungPa = ShoreAToYoungPa(Spec.ShoreA);
		AreaM2 = 0.25 * KPi * (Spec.OuterDiameterM * Spec.OuterDiameterM - Spec.InnerDiameterM * Spec.InnerDiameterM);
	}

	double FBumper::ForceAt(double TravelM) const
	{
		const double Squash = TravelM - Spec.ContactTravelM;
		if (!(Squash > 0.0))
		{
			return 0.0;
		}
		// lambda cannot reach 0 (an incompressible solid has to go somewhere); the curve
		// rises as 1/lambda^2, which is the bump stop's whole job.
		const double Lambda = std::max(1.0 - Squash / Spec.FreeLengthM, 0.05);
		return AreaM2 * (YoungPa / 3.0) * (1.0 / (Lambda * Lambda) - Lambda);
	}

	double FrictionForce(const FFrictionSpec& Spec, double VelocityMs, double BushingNormalSumN)
	{
		const double S = std::fabs(VelocityMs);
		const double Stribeck = std::exp(-Square(S / Spec.StribeckVelocityMs));
		const double Magnitude = Spec.SealSlidingN + (Spec.SealBreakawayN - Spec.SealSlidingN) * Stribeck
			+ Spec.BushingFrictionCoeff * std::fabs(BushingNormalSumN);
		return Magnitude * std::tanh(VelocityMs / Spec.RegularisationVelocityMs);
	}
}

// ---------------------------------------------------------------------------
// Bench: the air spring. The reference 250 has coils; this is the class's other
// spring (WP XACT AER, KYB/Showa air), built so a coil-vs-air comparison is honest.
// ---------------------------------------------------------------------------

namespace DaBike::Suspension::AirSpringBench
{
	/** A WP AER 48-style air leg. Charge 10.5 bar (BikeEngineering 3.4, WP's standard for
	 *  the 450); the chamber sizes are [typical, confirm]. */
	FAirSpringSpec ExampleAer()
	{
		FAirSpringSpec S;
		S.PistonDiameterM = 38.0 * KMmToM;
		S.ShaftDiameterM = 16.0 * KMmToM;
		S.MainVolumeM3 = 600.0 * KCcToM3;
		S.NegativeVolumeM3 = 40.0 * KCcToM3;
		S.BalancePortTravelM = 8.0 * KMmToM;
		S.ChargePressurePa = 10.5 * KBarToPa;
		return S;
	}
}

DABIKE_BENCH(SuspAirSpring, "airspring", "air spring with negative chamber and balance port (WP AER-style example)")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	const FAirSpringSpec S = AirSpringBench::ExampleAer();
	const double T20 = CelsiusToK(20.0);

	B.Section("force vs travel, 10.5 bar, n = 1.3 (one air leg)");
	B.Printf("  %8s %12s %12s %10s", "x mm", "main bar", "negative bar", "force N");
	for (double X = 0.0; X <= 310.0001; X += 31.0)
	{
		const FAirSpringForce F = AirSpringForce(S, X * KMmToM, T20);
		B.Printf("  %8.0f %12.2f %12.2f %10.0f", X, F.MainPa / KBarToPa, F.NegativePa / KBarToPa, F.ForceN);
	}
	const double Ap = 0.25 * KPi * Square(S.PistonDiameterM);
	const double As = 0.25 * KPi * Square(S.ShaftDiameterM);
	B.Check("force at full extension (port open) = charge x shaft area", AirSpringForce(S, 0.0, T20).ForceN,
		S.ChargePressurePa * As * (1 - 1e-9), S.ChargePressurePa * As * (1 + 1e-9), "N", "equal pressures: only the shaft area is unbalanced");
	B.Printf("  without the negative chamber the leg would start at %.0f N: the negative chamber removes the breakaway step",
		S.ChargePressurePa * Ap);
	// Isothermal: the sealed main chamber obeys Boyle's law from the port.
	FAirSpringSpec Iso = S;
	Iso.PolytropicIndex = 1.0;
	const FAirSpringForce Fp = AirSpringForce(Iso, S.BalancePortTravelM, T20);
	const FAirSpringForce F2 = AirSpringForce(Iso, 0.2, T20);
	const double Vp = S.MainVolumeM3 - Ap * S.BalancePortTravelM;
	const double V2 = S.MainVolumeM3 - Ap * 0.2;
	B.Check("isothermal main chamber: p V constant past the port", (F2.MainPa * V2) / (Fp.MainPa * Vp), 1.0 - 1e-12, 1.0 + 1e-12, "", "Boyle's law");
	B.Check("10 K warmer: pressure x T ratio", AirSpringForce(S, 0.15, T20 + 10.0).MainPa / AirSpringForce(S, 0.15, T20).MainPa,
		(T20 + 10.0) / T20 - 1e-12, (T20 + 10.0) / T20 + 1e-12, "", "ideal gas at fixed volume");
	B.Printf("  a race warms the air leg: MXA reports ~6 psi gained in a moto, which this charge reaches at %.0f K warmer",
		6.0 * KPsiToPa / (S.ChargePressurePa + KAtmPa) * T20);
	B.Printf("  progression: %.0f N at 100 mm, %.0f N at 200 mm, %.0f N at 300 mm",
		AirSpringForce(S, 0.1, T20).ForceN, AirSpringForce(S, 0.2, T20).ForceN, AirSpringForce(S, 0.3, T20).ForceN);
}
