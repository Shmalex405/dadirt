// Brake.cpp — hydraulic disc brake torque and disc heat. Engine-free.
// docs/bike/Wheel.md section 7.

#include "Bike/Wheel/Brake.h"

#include <algorithm>

namespace DaBike::Wheel
{
	namespace BrakeDetail
	{
		// Dry air at 300 K, 1 atm. [Incropera & DeWitt, Fundamentals of Heat and Mass Transfer, Table A.4]
		constexpr double KAirDensity300 = 1.1614;          // kg/m3
		constexpr double KAirViscosity300 = 184.6e-7;      // Pa s
		constexpr double KAirConductivity300 = 26.3e-3;    // W/(m K)
		constexpr double KStefanBoltzmann = 5.670374419e-8; // W/(m2 K4), CODATA 2018
	}

	FBrakeSpec FrontBrakeSpec()
	{
		return FBrakeSpec{};
	}

	FBrakeSpec RearBrakeSpec()
	{
		FBrakeSpec S;
		// Pedal: pivot to the footpad / pivot to the master cylinder rod. [typical, confirm: measure the pedal]
		S.LeverPivotToInputM = 0.150;
		S.LeverPivotToPushrodM = 0.040;
		// 2027: master piston 11.0 -> 9.5 mm, caliper piston 25.4 -> 22.65 mm (the launch briefing rounded it
		// to 22.7), disc 240 -> 220 mm, system 180 g lighter. [manual, OSM 2027 p. 2-5; launch briefing, Y-JP/MF]
		S.MasterBoreM = 9.5e-3;
		S.PistonCount = 1;
		S.PistonBoreM[0] = 22.65e-3;
		S.PistonBoreM[1] = 0.0;
		S.Disc.OuterDiameterM = 0.220;                 // [manual: Y-EU, Y-US 2027]
		S.Disc.ThicknessM = 4.0e-3;                    // [typical, confirm: 4.0 mm new in the 2016 manual; wear limit 3.5 mm, manual, OSM 2027 p. 2-5]
		S.Disc.InnerDiameterM = 0.090;                 // [typical, confirm]
		S.Disc.SolidFraction = 0.60;                   // [typical, confirm]
		S.PadRadialHeightM = 0.026;                    // [typical, confirm]
		S.PadAreaM2 = 10.0e-4;                         // [typical, confirm]
		S.PadLiningM = 6.4e-3;                         // [typical, confirm: 2016 OSM 6.4 mm; limit 1.0 mm, manual, OSM 2027 p. 2-5]
		S.CaliperMassKg = 0.25;                        // [typical, confirm]
		S.CaliperAreaM2 = 0.015;                       // [typical, confirm]
		return S;
	}

	double PadMu(const FBrakeSpec& Spec, double TempK)
	{
		const int N = std::clamp(Spec.FrictionPointCount, 1, 8);
		if (TempK <= Spec.Friction[0].TempK)
		{
			return Spec.Friction[0].Mu;
		}
		for (int I = 1; I < N; ++I)
		{
			if (TempK <= Spec.Friction[I].TempK)
			{
				const double T = (TempK - Spec.Friction[I - 1].TempK) / (Spec.Friction[I].TempK - Spec.Friction[I - 1].TempK);
				return Spec.Friction[I - 1].Mu + T * (Spec.Friction[I].Mu - Spec.Friction[I - 1].Mu);
			}
		}
		return Spec.Friction[N - 1].Mu;
	}

	FBrakeDerived DeriveBrake(const FBrakeSpec& Spec)
	{
		FBrakeDerived B;
		B.Spec = Spec;
		B.LeverRatio = Spec.LeverPivotToInputM / Spec.LeverPivotToPushrodM;
		B.MasterAreaM2 = 0.25 * KPi * Square(Spec.MasterBoreM);
		for (int I = 0; I < std::clamp(Spec.PistonCount, 0, 4); ++I)
		{
			B.CaliperAreaM2 += 0.25 * KPi * Square(Spec.PistonBoreM[I]);
		}
		B.HydraulicRatio = B.CaliperAreaM2 / B.MasterAreaM2;

		// Pad band: outer edge just inside the disc edge, radial height h.
		// Effective radius for a worn-in pad (uniform wear: pressure x radius
		// constant) is the band's mean radius; uniform pressure (a new pad) gives
		// 2/3 (Ro^3 - Ri^3)/(Ro^2 - Ri^2), 0.3 % larger here. [Limpert ch. 2; Shigley, clutches and brakes]
		const double Ro = 0.5 * Spec.Disc.OuterDiameterM - Spec.PadEdgeMarginM;
		const double Ri = Ro - Spec.PadRadialHeightM;
		B.EffectiveRadiusM = 0.5 * (Ro + Ri);

		// Pressure p = F ratio / A_m; clamp per pad N = p A_c (floating: the body
		// pulls the far pad with the same force); torque = 2 mu N r_eff.
		B.ClampPerLeverN = B.LeverRatio * B.HydraulicRatio;
		B.TorquePerLeverNmPerN = 2.0 * B.ClampPerLeverN * B.EffectiveRadiusM;

		const FBrakeDiscSpec& D = Spec.Disc;
		const double Annulus = 0.25 * KPi * (Square(D.OuterDiameterM) - Square(D.InnerDiameterM));
		B.DiscMassKg = Annulus * D.SolidFraction * D.ThicknessM * D.DensityKgPerM3;
		B.DiscCoolingAreaM2 = 2.0 * Annulus * D.SolidFraction;
		B.DiscSweptAreaM2 = 2.0 * KPi * (Ro * Ro - Ri * Ri) * D.SolidFraction;
		const double Ro2 = Square(0.5 * D.OuterDiameterM);
		const double Ri2 = Square(0.5 * D.InnerDiameterM);
		B.DiscPolarInertiaKgM2 = 0.5 * B.DiscMassKg * (Ro2 + Ri2);
		B.DiscDiametralInertiaKgM2 = 0.25 * B.DiscMassKg * (Ro2 + Ri2) + B.DiscMassKg * Square(D.ThicknessM) / 12.0;

		// Heat partition between disc and pads (Newcomb & Spurr, in Limpert ch. 3):
		// gamma = 1 / (1 + (A_pad / A_disc) sqrt(rho c k pad / rho c k disc)).
		const double EffPad = Spec.PadDensityKgPerM3 * Spec.PadSpecificHeatJPerKgK * Spec.PadConductivityWPerMK;
		const double EffDisc = D.DensityKgPerM3 * D.SpecificHeatJPerKgK * D.ConductivityWPerMK;
		const double PadArea = 2.0 * Spec.PadAreaM2;
		B.DiscHeatShare = 1.0 / (1.0 + (PadArea / B.DiscSweptAreaM2) * std::sqrt(EffPad / EffDisc));
		return B;
	}

	double DiscConvectionWPerM2K(double SpeedMs, double DiscDiameterM, double DiscTempK, double AmbientK)
	{
		const double Kd = BrakeDetail::KAirConductivity300 / DiscDiameterM;
		const double Re = BrakeDetail::KAirDensity300 * std::fabs(SpeedMs) * DiscDiameterM / BrakeDetail::KAirViscosity300;
		const double Laminar = 0.70 * Kd * std::pow(Re, 0.55);
		const double Turbulent = 0.04 * Kd * std::pow(Re, 0.8);
		const double DeltaT = std::max(DiscTempK - AmbientK, 0.0);
		const double Natural = 1.42 * std::pow(DeltaT / DiscDiameterM, 0.25);
		return std::max(std::max(Laminar, Turbulent), Natural);
	}

	FBrakeTorque BrakeTorque(const FBrakeDerived& Brake, const FBrakeState& State, double LeverForceN, double WheelOmegaRadS)
	{
		const FBrakeSpec& S = Brake.Spec;
		FBrakeTorque Out;
		const double Input = std::max(LeverForceN, 0.0);
		Out.PressurePa = Input * Brake.LeverRatio / Brake.MasterAreaM2;
		Out.ClampN = Out.PressurePa * Brake.CaliperAreaM2;
		Out.Mu = PadMu(S, State.DiscTempK);
		Out.FadeRatio = Out.Mu / std::max(S.Friction[0].Mu, 1.0e-6);
		Out.TorqueCapacityNm = 2.0 * Out.Mu * Out.ClampN * Brake.EffectiveRadiusM;
		const double AbsOmega = std::fabs(WheelOmegaRadS);
		Out.TorqueNm = AbsOmega > 0.0 ? (WheelOmegaRadS > 0.0 ? -Out.TorqueCapacityNm : Out.TorqueCapacityNm) : 0.0;
		Out.DissipatedPowerW = Out.TorqueCapacityNm * AbsOmega;
		return Out;
	}

	FBrakeHeat Step(const FBrakeDerived& Brake, FBrakeState& State, double DissipatedPowerW, double SpeedMs, double Dt)
	{
		const FBrakeSpec& S = Brake.Spec;
		FBrakeHeat Out;
		const double P = std::max(DissipatedPowerW, 0.0);

		// Disc: m c dT/dt = gamma P - h A (T - Ta) - eps sigma A (T^4 - Ta^4) - G (T - Tcal)
		const double Ta = State.AmbientTempK;
		Out.ConvectionWPerM2K = DiscConvectionWPerM2K(SpeedMs, S.Disc.OuterDiameterM, State.DiscTempK, Ta);
		const double A = Brake.DiscCoolingAreaM2;
		const double Td = State.DiscTempK;
		const double Tc = State.CaliperTempK;
		const double QConv = Out.ConvectionWPerM2K * A * (Td - Ta);
		const double QRad = S.Disc.Emissivity * BrakeDetail::KStefanBoltzmann * A * (Td * Td * Td * Td - Ta * Ta * Ta * Ta);
		const double QToCaliper = S.CaliperConductanceWPerK * (Td - Tc);
		const double DiscCap = Brake.DiscMassKg * S.Disc.SpecificHeatJPerKgK;
		State.DiscTempK += (Brake.DiscHeatShare * P - QConv - QRad - QToCaliper) * Dt / DiscCap;

		// Caliper (and its fluid): the pads' share of the heat, conduction from
		// the disc, its own convection at the same air speed.
		const double HCal = DiscConvectionWPerM2K(SpeedMs, S.Disc.OuterDiameterM, Tc, Ta);
		const double CalCap = S.CaliperMassKg * S.CaliperSpecificHeatJPerKgK;
		State.CaliperTempK += ((1.0 - Brake.DiscHeatShare) * P + QToCaliper - HCal * S.CaliperAreaM2 * (Tc - Ta)) * Dt / CalCap;
		State.HeatInJ += P * Dt;

		Out.DiscTempK = State.DiscTempK;
		Out.CaliperTempK = State.CaliperTempK;
		Out.bFluidBoiling = State.CaliperTempK >= (S.bFluidWet ? S.FluidBoilWetK : S.FluidBoilDryK);
		return Out;
	}
}

// ===========================================================================
// Benches: brake torque, and brake heat
// ===========================================================================

#include "Bike/Wheel/WheelAssembly.h"

#include <cstdio>

namespace DaBike::Wheel::BrakeBenchDetail
{
	/** Effective rolling radius of a reference tyre at its static load, m. */
	double RollingRadiusM(bool bFront, const FBikeReference& Bike)
	{
		const FWheelSpec W = bFront ? FrontWheelSpec(Bike) : RearWheelSpec(Bike);
		const FTyreDerived T = DeriveTyre(W.Tyre, W.Structure.Rim.FlangeHeightM, W.Structure.Rim.InnerWidthM);
		return TyreUnderLoad(T, W.Tyre.PressurePa, 0.0, W.StaticLoadN).EffectiveRollingRadiusM;
	}

	/** Lever force that makes the brake hold TorqueNm at its present temperature. */
	double LeverForFor(const FBrakeDerived& B, const FBrakeState& S, double TorqueNm)
	{
		const double PerN = BrakeTorque(B, S, 1.0, 1.0).TorqueCapacityNm;
		return PerN > 0.0 ? TorqueNm / PerN : 0.0;
	}
}

DABIKE_BENCH(WheelBrakes, "brakes", "brake torque from lever and pedal force; what the dirt can take; the stoppie threshold")
{
	using namespace DaBike;
	using namespace DaBike::Wheel;
	using namespace DaBike::Wheel::BrakeBenchDetail;
	const FBikeReference Bike;
	const double M = Bike.TotalMassKg();
	const double Rf = RollingRadiusM(true, Bike);
	const double Rr = RollingRadiusM(false, Bike);
	const FBrakeDerived Fb = DeriveBrake(FrontBrakeSpec());
	const FBrakeDerived Rb = DeriveBrake(RearBrakeSpec());
	const FBrakeState Cold;
	const double MuCold = PadMu(Fb.Spec, Cold.DiscTempK);

	B.Section("front: 270 mm disc, floating caliper 2 x 25.40 mm, 9.52 mm master (OSM 2027 p. 2-5)");
	B.Printf("  lever ratio %.2f, master %.1f mm2, caliper %.0f mm2, hydraulic ratio %.2f -> %.1f N of pad clamp per N at the lever",
		Fb.LeverRatio, Fb.MasterAreaM2 * 1.0e6, Fb.CaliperAreaM2 * 1.0e6, Fb.HydraulicRatio, Fb.ClampPerLeverN);
	B.Printf("  pad centroid at r_eff = %.1f mm; pad mu %.2f cold; T = 2 mu p A r_eff = %.2f N m per N at the lever; tyre rolling radius %.1f mm",
		Fb.EffectiveRadiusM * 1000.0, MuCold, MuCold * Fb.TorquePerLeverNmPerN, Rf * 1000.0);
	B.Printf("  lever N   pressure bar   clamp kN   torque N m   force at the tyre N   front brake alone, g");
	for (int F = 25; F <= 250; F += 25)
	{
		const FBrakeTorque T = BrakeTorque(Fb, Cold, F, 1.0);
		B.Printf("  %5d      %6.1f        %5.2f      %6.0f          %6.0f               %4.2f", F, T.PressurePa / KBarToPa, T.ClampN * 1.0e-3,
			T.TorqueCapacityNm, T.TorqueCapacityNm / Rf, T.TorqueCapacityNm / Rf / (M * KGravity));
	}
	const double T100 = BrakeTorque(Fb, Cold, 100.0, 1.0).TorqueCapacityNm;
	const double T200 = BrakeTorque(Fb, Cold, 200.0, 1.0).TorqueCapacityNm;
	B.Check("front torque at a 200 N pull", T200, 300.0, 2000.0, "N m", "BikeEngineering.md 3.3: a 200 N pull gives hundreds of N m at the front");
	B.Check("front hydraulic ratio", Fb.HydraulicRatio, 14.22, 14.25, "", "Reference250.md 7: 2 x 25.40^2 / 9.52^2 = 14.237 (OSM 2027 p. 2-5)");
	{
		FBrakeSpec Alt = FrontBrakeSpec();
		Alt.PistonBoreM[0] = Alt.PistonBoreM[1] = 22.65e-3;
		const FBrakeDerived A = DeriveBrake(Alt);
		const double TAlt = BrakeTorque(A, Cold, 100.0, 1.0).TorqueCapacityNm;
		B.Printf("  at a 100 N pull: %.0f N m; the 2015 manual's 2 x 22.65 mm caliper (the old placeholder) would give %.0f N m (%.0f %% less)",
			T100, TAlt, 100.0 * (1.0 - TAlt / T100));
	}

	B.Section("rear: 220 mm disc, one 22.65 mm piston, 9.5 mm master (OSM 2027 p. 2-5)");
	B.Printf("  pedal ratio %.2f, hydraulic ratio %.3f, r_eff %.1f mm, %.2f N m per N on the pedal (mu %.2f); tyre rolling radius %.1f mm",
		Rb.LeverRatio, Rb.HydraulicRatio, Rb.EffectiveRadiusM * 1000.0, MuCold * Rb.TorquePerLeverNmPerN, MuCold, Rr * 1000.0);
	// The range was 5.70-5.72 for the launch briefing's rounded 22.7 mm piston; the OSM's 22.65 mm gives 5.684.
	B.Check("rear hydraulic ratio, 2027", Rb.HydraulicRatio, 5.67, 5.70, "", "Reference250.md 7: (22.65 / 9.5)^2 = 5.684 (OSM 2027 p. 2-5)");
	FBrakeSpec Old = RearBrakeSpec();
	Old.MasterBoreM = 11.0e-3;
	Old.PistonBoreM[0] = 25.4e-3;
	Old.Disc.OuterDiameterM = 0.240;
	const FBrakeDerived Ob = DeriveBrake(Old);
	B.Check("rear hydraulic ratio, 2026", Ob.HydraulicRatio, 5.33, 5.34, "", "Reference250.md 7: (25.4 / 11.0)^2 = 5.332");
	B.Printf("  pedal N   pressure bar   torque N m (2027)   torque N m (2026: 240 mm, 25.4 / 11.0)");
	for (int F = 50; F <= 500; F += 50)
	{
		const FBrakeTorque T = BrakeTorque(Rb, Cold, F, 1.0);
		B.Printf("  %5d      %6.1f          %6.0f               %6.0f", F, T.PressurePa / KBarToPa, T.TorqueCapacityNm, BrakeTorque(Ob, Cold, F, 1.0).TorqueCapacityNm);
	}
	B.Printf("  same pedal force, 2027 / 2026 torque = %.3f: the bigger hydraulic ratio almost cancels the smaller disc; Yamaha's aim was feel and mass",
		Rb.TorquePerLeverNmPerN / Ob.TorquePerLeverNmPerN);

	B.Section("what the dirt can take (front brake alone, then rear alone), and the stoppie");
	const double P = Bike.WheelbaseM;
	const double H = Bike.CogHeightM;
	const double Ar = Bike.FrontShare * P;      // centre of mass ahead of the rear axle
	B.Printf("  bike + rider %.0f kg, wheelbase %.0f mm, centre of mass %.0f mm ahead of the rear axle, %.0f mm up", M, P * 1000.0, Ar * 1000.0, H * 1000.0);
	B.Printf("  soil            mu    front locks at   front torque   lever N   |  rear locks at   rear torque   pedal N");
	const double Phis[2] = { 32.0, 42.0 };
	const char* Names[2] = { "loose (32 deg)", "dense (42 deg)" };
	double LeverLockDense = 0.0, TLockDense = 0.0;
	for (int I = 0; I < 2; ++I)
	{
		const double Mu = std::tan(Phis[I] * KDegToRad);
		const double Af = Mu * KGravity * Ar / (P - Mu * H);                      // front-only: mu N_f = m a, N_f = m (g a_r + a h) / p
		const double Nf = M * (KGravity * Ar + Af * H) / P;
		const double Tf = Mu * Nf * Rf;
		const double Arr = Mu * KGravity * (P - Ar) / (P + Mu * H);               // rear-only: N_r = m (g (p - a_r) - a h) / p
		const double Nr = M * (KGravity * (P - Ar) - Arr * H) / P;
		const double Tr = Mu * Nr * Rr;
		const double Lever = LeverForFor(Fb, Cold, Tf);
		B.Printf("  %-15s %.2f   %.2f g          %5.0f N m      %5.0f     |  %.2f g         %5.0f N m      %5.0f", Names[I], Mu, Af / KGravity, Tf, Lever,
			Arr / KGravity, Tr, LeverForFor(Rb, Cold, Tr));
		if (I == 1)
		{
			LeverLockDense = Lever;
			TLockDense = Tf;
		}
	}
	B.Check("lever force that locks the front on dense dirt", LeverLockDense, 20.0, 200.0, "N",
		"BikeEngineering.md 3.3: the brake gives more than the tyre can transmit on dirt; soil phi from docs/SoilPhysics.md 2");
	const double AStoppie = KGravity * (P - Ar) / H;
	const double TStoppie = M * AStoppie * Rf;
	B.Printf("  stoppie (rear lifts): deceleration %.2f g needs %.0f N m at the front (%.0f N at the lever) and a tyre-ground mu of %.2f",
		AStoppie / KGravity, TStoppie, LeverForFor(Fb, Cold, TStoppie), (P - Ar) / H);
	B.Check("stoppie torque / dense-dirt locking torque", TStoppie / TLockDense, 1.0, 5.0, "",
		"on flat dirt the front tyre slides before the rear lifts: mu needed (p - a_r) / h exceeds tan 42 deg");
}

DABIKE_BENCH(WheelBrakeHeat, "brakeheat", "disc heat: ten hard stops from 60 km/h, then a long downhill drag; fade and fluid")
{
	using namespace DaBike;
	using namespace DaBike::Wheel;
	using namespace DaBike::Wheel::BrakeBenchDetail;
	const FBikeReference Bike;
	const double M = Bike.TotalMassKg();
	const double Rf = RollingRadiusM(true, Bike);
	const double Rr = RollingRadiusM(false, Bike);
	const FBrakeDerived Fb = DeriveBrake(FrontBrakeSpec());
	const FBrakeDerived Rb = DeriveBrake(RearBrakeSpec());
	const double Dt = 1.0 / 960.0;
	const double P = Bike.WheelbaseM;
	const double H = Bike.CogHeightM;
	const double Ar = Bike.FrontShare * P;

	B.Section("the discs");
	B.Printf("  front %.0f x %.1f mm: %.3f kg, cooling area %.0f cm2, heat share into the disc %.3f",
		Fb.Spec.Disc.OuterDiameterM * 1000.0, Fb.Spec.Disc.ThicknessM * 1000.0, Fb.DiscMassKg, Fb.DiscCoolingAreaM2 * 1.0e4, Fb.DiscHeatShare);
	B.Printf("  rear  %.0f x %.1f mm: %.3f kg, cooling area %.0f cm2, heat share into the disc %.3f",
		Rb.Spec.Disc.OuterDiameterM * 1000.0, Rb.Spec.Disc.ThicknessM * 1000.0, Rb.DiscMassKg, Rb.DiscCoolingAreaM2 * 1.0e4, Rb.DiscHeatShare);
	B.Printf("  speed     h (Limpert, crossflow)   h (Cobb & Saunders, disc spinning in still air)   [disc at 100 C]");
	const double Speeds[5] = { 0.0, 10.0, 30.0, 60.0, 90.0 };
	for (double Kmh : Speeds)
	{
		const double V = Kmh * KKmhToMs;
		const double Rd = 0.5 * Fb.Spec.Disc.OuterDiameterM;
		const double Nu = BrakeDetail::KAirViscosity300 / BrakeDetail::KAirDensity300;   // kinematic viscosity, m2/s
		const double ReW = (V / Rf) * Rd * Rd / Nu;
		const double Hcs = 0.36 * std::sqrt(ReW) * BrakeDetail::KAirConductivity300 / Rd;   // Cobb & Saunders: Nu = 0.36 Re^0.5, laminar
		B.Printf("  %3.0f km/h   %6.1f W/(m2 K)            %6.1f W/(m2 K)", Kmh,
			DiscConvectionWPerM2K(V, Fb.Spec.Disc.OuterDiameterM, CelsiusToK(100.0), KStdTempK), Hcs);
	}

	// ---------------------------------------------------------------- stops
	const double V0 = 60.0 * KKmhToMs;
	const double Decel = 0.7 * KGravity;
	const double FrontShare = (Ar + (Decel / KGravity) * H) / P;   // braking split as the loads split
	B.Section("ten hard stops from 60 km/h at 0.7 g, one every 30 s, riding at 45 km/h between");
	B.Printf("  braking force split %.0f / %.0f front / rear (the loads under 0.7 g); each stop puts %.1f kJ into the brakes",
		100.0 * FrontShare, 100.0 * (1.0 - FrontShare), 0.5 * M * V0 * V0 * 1.0e-3);
	B.Printf("  stop  front disc C  rear disc C   front mu   lever N   pedal N   front caliper C  rear caliper C");
	FBrakeState Sf, Sr;
	double FirstRiseF = 0.0, FirstEnergy = 0.0;
	for (int Stop = 1; Stop <= 10; ++Stop)
	{
		const double T0f = Sf.DiscTempK;
		double V = V0;
		double LeverEnd = 0.0, PedalEnd = 0.0, PeakF = 0.0, PeakR = 0.0, MuEnd = 0.0;
		while (V > 0.0)
		{
			const double Tf = FrontShare * M * Decel * Rf;
			const double Tr = (1.0 - FrontShare) * M * Decel * Rr;
			const double Lever = LeverForFor(Fb, Sf, Tf);
			const double Pedal = LeverForFor(Rb, Sr, Tr);
			const FBrakeTorque Bf = BrakeTorque(Fb, Sf, Lever, V / Rf);
			const FBrakeTorque Br = BrakeTorque(Rb, Sr, Pedal, V / Rr);
			Step(Fb, Sf, Bf.DissipatedPowerW, V, Dt);
			Step(Rb, Sr, Br.DissipatedPowerW, V, Dt);
			V -= Decel * Dt;
			LeverEnd = Lever;
			PedalEnd = Pedal;
			MuEnd = Bf.Mu;
			PeakF = std::max(PeakF, Sf.DiscTempK);
			PeakR = std::max(PeakR, Sr.DiscTempK);
		}
		if (Stop == 1)
		{
			FirstRiseF = Sf.DiscTempK - T0f;
			FirstEnergy = Sf.HeatInJ + Sr.HeatInJ;
		}
		B.Printf("  %4d     %6.0f       %6.0f       %.3f     %5.0f     %5.0f        %6.0f          %6.0f", Stop, PeakF - KZeroCelsiusK, PeakR - KZeroCelsiusK,
			MuEnd, LeverEnd, PedalEnd, Sf.CaliperTempK - KZeroCelsiusK, Sr.CaliperTempK - KZeroCelsiusK);
		const double Ride = 30.0 - V0 / Decel;
		for (double T = 0.0; T < Ride; T += Dt)
		{
			Step(Fb, Sf, 0.0, 45.0 * KKmhToMs, Dt);
			Step(Rb, Sr, 0.0, 45.0 * KKmhToMs, Dt);
		}
	}
	const double Ke = 0.5 * M * V0 * V0;
	B.Check("first stop: heat into both brakes / kinetic energy", FirstEnergy / Ke, 0.995, 1.005, "", "energy conservation, 1/2 m v^2");
	const double Expected = Fb.DiscHeatShare * FrontShare * Ke / (Fb.DiscMassKg * Fb.Spec.Disc.SpecificHeatJPerKgK);
	B.Printf("  first stop front disc rise %.1f K; gamma E / (m c) = %.1f K (no cooling)", FirstRiseF, Expected);
	B.Check("first stop rise / lumped estimate", FirstRiseF / Expected, 0.93, 1.005, "", "disc as a lumped mass; it cools a little during the 2.4 s stop");

	// ---------------------------------------------------------------- abuse: fade
	{
		const double DecelHard = 0.9 * KGravity;
		const double ShareHard = (Ar + 0.9 * H) / P;
		B.Section("fade: 30 stops from 60 km/h at 0.9 g, one every 8 s (abuse: what a hot brake does)");
		B.Printf("  stop  front disc C   front mu   fade   lever N   front caliper C   fluid");
		FBrakeState Af, Arr;
		double FirstLever = 0.0, LastLever = 0.0;
		for (int Stop = 1; Stop <= 30; ++Stop)
		{
			double V = V0;
			double Lever = 0.0, PeakF = 0.0, MuEnd = 0.0, Fade = 1.0;
			bool bBoil = false;
			while (V > 0.0)
			{
				Lever = LeverForFor(Fb, Af, ShareHard * M * DecelHard * Rf);
				const double Pedal = LeverForFor(Rb, Arr, (1.0 - ShareHard) * M * DecelHard * Rr);
				const FBrakeTorque Bf = BrakeTorque(Fb, Af, Lever, V / Rf);
				const FBrakeTorque Br = BrakeTorque(Rb, Arr, Pedal, V / Rr);
				const FBrakeHeat Hf = Step(Fb, Af, Bf.DissipatedPowerW, V, Dt);
				Step(Rb, Arr, Br.DissipatedPowerW, V, Dt);
				V -= DecelHard * Dt;
				PeakF = std::max(PeakF, Af.DiscTempK);
				MuEnd = Bf.Mu;
				Fade = Bf.FadeRatio;
				bBoil = bBoil || Hf.bFluidBoiling;
			}
			if (Stop == 1)
			{
				FirstLever = Lever;
			}
			LastLever = Lever;
			if (Stop <= 3 || Stop % 3 == 0)
			{
				B.Printf("  %4d     %6.0f        %.3f    %.2f    %5.0f        %6.0f          %s", Stop, PeakF - KZeroCelsiusK, MuEnd, Fade, Lever,
					Af.CaliperTempK - KZeroCelsiusK, bBoil ? "BOILING (dry DOT 4)" : "");
			}
			const double Ride = 8.0 - V0 / DecelHard;
			for (double T = 0.0; T < Ride; T += Dt)
			{
				Step(Fb, Af, 0.0, 30.0 * KKmhToMs, Dt);
				Step(Rb, Arr, 0.0, 30.0 * KKmhToMs, Dt);
			}
		}
		B.Printf("  the lever force for the same stop went from %.0f N to %.0f N as the pads faded", FirstLever, LastLever);
	}

	// ---------------------------------------------------------------- downhill
	B.Section("long downhill: 2 km at 10 % grade, held at 30 km/h on both brakes, 50 / 50");
	FBrakeState Df, Dr;
	const double Vd = 30.0 * KKmhToMs;
	const double SinT = 0.10 / std::sqrt(1.0 + 0.01);
	const double FTot = M * KGravity * SinT;
	B.Printf("  holding force %.0f N, power %.2f kW into the brakes", FTot, FTot * Vd * 1.0e-3);
	B.Printf("  time s   front disc C  rear disc C   front mu  rear mu   lever N  pedal N   front caliper C  rear caliper C");
	const double Duration = 2000.0 / Vd;
	const double SteadyAt = 1800.0;
	double LastPrint = -1.0e9;
	for (double T = 0.0; T <= SteadyAt; T += Dt)
	{
		// The drag is held on past the end of the hill, to reach steady state and check it.
		const double Tf = 0.5 * FTot * Rf;
		const double Tr = 0.5 * FTot * Rr;
		const double Lever = LeverForFor(Fb, Df, Tf);
		const double Pedal = LeverForFor(Rb, Dr, Tr);
		const FBrakeTorque Bf = BrakeTorque(Fb, Df, Lever, Vd / Rf);
		const FBrakeTorque Br = BrakeTorque(Rb, Dr, Pedal, Vd / Rr);
		const FBrakeHeat Hf = Step(Fb, Df, Bf.DissipatedPowerW, Vd, Dt);
		const FBrakeHeat Hr = Step(Rb, Dr, Br.DissipatedPowerW, Vd, Dt);
		const bool bPrintTime = (T <= Duration + Dt && T - LastPrint >= 30.0) || (T > Duration && std::fabs(T - SteadyAt) < Dt);
		if (bPrintTime)
		{
			LastPrint = T;
			B.Printf("  %6.0f     %6.0f       %6.0f       %.3f     %.3f    %5.0f    %5.0f       %6.0f%s       %6.0f%s", T, Df.DiscTempK - KZeroCelsiusK, Dr.DiscTempK - KZeroCelsiusK,
				Bf.Mu, Br.Mu, Lever, Pedal, Df.CaliperTempK - KZeroCelsiusK, Hf.bFluidBoiling ? " BOIL" : "",
				Dr.CaliperTempK - KZeroCelsiusK, Hr.bFluidBoiling ? " BOIL" : "");
		}
	}
	B.Printf("  (the hill ends at %.0f s; the last row holds the same drag to %.0f s to reach steady state)", Duration, SteadyAt);
	B.Printf("  DOT 4 boils at %.0f C dry, %.0f C wet (3.7 %% water)", Fb.Spec.FluidBoilDryK - KZeroCelsiusK, Fb.Spec.FluidBoilWetK - KZeroCelsiusK);
	{
		// Steady state of the front disc on its own balance, with the caliper where the run left it.
		const double Pf = Fb.DiscHeatShare * 0.5 * FTot * Vd;
		const FBrakeSpec& S = Fb.Spec;
		const double Ta = Df.AmbientTempK;
		const double Tc = Df.CaliperTempK;
		auto Balance = [&](double Td) {
			const double Hc = DiscConvectionWPerM2K(Vd, S.Disc.OuterDiameterM, Td, Ta);
			const double A = Fb.DiscCoolingAreaM2;
			return Pf - Hc * A * (Td - Ta) - S.Disc.Emissivity * BrakeDetail::KStefanBoltzmann * A * (Td * Td * Td * Td - Ta * Ta * Ta * Ta) - S.CaliperConductanceWPerK * (Td - Tc);
		};
		const double TSteady = SolveBisect(Balance, Ta, Ta + 1500.0);
		B.Printf("  front disc steady state from its heat balance: %.0f C; the run: %.0f C", TSteady - KZeroCelsiusK, Df.DiscTempK - KZeroCelsiusK);
		B.Check("downhill: run / heat-balance steady state (K above ambient)", (Df.DiscTempK - Ta) / (TSteady - Ta), 0.98, 1.02, "",
			"the lumped disc must settle where heat in = convection + radiation + conduction out");
	}
}
