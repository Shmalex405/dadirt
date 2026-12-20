// ShockBench.cpp — the shock's benches: shockspring, shockdyno, cavitation.
// What they print and check is quoted in docs/bike/Suspension.md section 8.

#include "Bike/Suspension/RearShock.h"
#include "Bike/Suspension/SuspensionBenchRef.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension::ShockBenchDetail
{
	const FRearShock& ReferenceShock()
	{
		static const FRearShock Shock = []
		{
			FRearShock S;
			S.Derive();
			return S;
		}();
		return Shock;
	}

	/** Shock stroke per metre of rear wheel travel, averaged over the stroke. The chassis
	 *  owns the real (rising) curve; this mean is only for judging the shock alone. */
	double MeanLinkRatio(const FRearShock& S) { return S.Spec.StrokeM / BenchRef::KRearWheelTravelM; }

	double StaticForce(const FRearShock& S, double Stroke, double TempK)
	{
		FRearShockState St;
		St.OilTempK = TempK;
		const FRearShockForce F = S.Force(St, Stroke, 0.0);
		return F.SpringN + F.GasN + F.BumperN;
	}

	double Damping(const FRearShock& S, double V, double TempK)
	{
		return S.Damper.Force(V, TempK, S.GasPressurePa(0.5 * S.Spec.StrokeM, TempK), KAtmPa).DampingN;
	}

	/** Flow a valve passes at a pressure drop (inverting its solve). */
	double ValveFlowAt(const FValve& V, bool bCompression, double Dp, const FOilProps& Oil)
	{
		if (!(Dp > 0.0))
		{
			return 0.0;
		}
		double Hi = 1.0e-6;
		while (V.Solve(bCompression, Hi, Oil).PressurePa < Dp && Hi < 1.0)
		{
			Hi *= 2.0;
		}
		return SolveBisect([&](double Q) { return V.Solve(bCompression, Q, Oil).PressurePa - Dp; }, 0.0, Hi, Hi * 1.0e-9, 80);
	}
}

DABIKE_BENCH(SuspShockSpring, "shockspring", "shock: coil spring, nitrogen, bump rubber, static force vs stroke, sag estimate")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::ShockBenchDetail;
	const FRearShock& S = ReferenceShock();
	const FCoilSpring& Sp = S.Spring;
	const double T20 = CelsiusToK(20.0);

	B.Section("coil spring, as drawn");
	B.Printf("  rate %.1f N/mm, free %.1f mm, installed %.1f mm (preload %.1f mm), wire %.2f mm, mean coil %.1f mm (ID %.1f)",
		Sp.Spec.RateNPerM * 1e-3, Sp.Spec.FreeLengthM * 1e3, (Sp.Spec.FreeLengthM - S.Spec.SpringPreloadM) * 1e3, S.Spec.SpringPreloadM * 1e3,
		Sp.Spec.WireDiameterM * 1e3, Sp.Spec.MeanCoilDiameterM * 1e3, (Sp.Spec.MeanCoilDiameterM - Sp.Spec.WireDiameterM) * 1e3);
	B.Printf("  active coils %.2f, total %.2f, pitch %.2f mm, solid %.1f mm, mass %.2f kg (moving %.2f kg), surge %.0f Hz",
		Sp.ActiveCoils, Sp.TotalCoils, Sp.PitchM * 1e3, Sp.SolidLengthM * 1e3, Sp.MassKg, Sp.EffectiveMassKg, Sp.SurgeHz);
	const double Full = S.Spec.SpringPreloadM + S.Spec.StrokeM;
	const double RateBack = Sp.Spec.ShearModulusPa * std::pow(Sp.Spec.WireDiameterM, 4) / (8.0 * std::pow(Sp.Spec.MeanCoilDiameterM, 3) * Sp.ActiveCoils);
	B.Check("rate from the drawn coil", RateBack * 1e-3, 53.999, 54.001, "N/mm", "OSM 2027 p.10-4: 54 N/mm");
	B.Check("coil-bind margin at full stroke", (Sp.BindDeflectionM - Full) * 1e3, 1.0, 1.0e3, "mm", "must not go solid inside the stroke");
	B.Check("wire shear stress at full stroke / allowable", Sp.ShearStressAt(Full) / Sp.AllowableShearPa, 0.0, 1.0, "",
		"Shigley Table 10-6: 75 % of Sut, Cr-Si set removed");
	B.Check("spring force at full extension", Sp.ForceAt(S.Spec.SpringPreloadM), 377.999, 378.001, "N", "54 N/mm x 7.0 mm preload = 378 N [manual, OSM 2027; Reference250 derived]");
	B.Printf("  preload range %.1f-%.1f mm (%.0f-%.0f N), %.1f mm per turn of the ring [OSM 2027]", S.Spec.SpringPreloadMinM * 1e3, S.Spec.SpringPreloadMaxM * 1e3,
		Sp.ForceAt(S.Spec.SpringPreloadMinM), Sp.ForceAt(S.Spec.SpringPreloadMaxM), S.Spec.PreloadPerTurnM * 1e3);

	B.Section("nitrogen");
	const double Gas0 = (S.GasPressurePa(0.0, T20) - KAtmPa) * S.Damper.RodAreaM2;
	B.Printf("  %.0f kPa charge on a %.0f mm shaft (%.1f cm3 swept into %.0f cm3 of gas over the stroke)",
		S.Spec.GasChargePa * 1e-3, S.Spec.Damper.RodDiameterM * 1e3, S.Damper.RodAreaM2 * S.Spec.StrokeM / KCcToM3, S.Spec.GasVolumeM3 / KCcToM3);
	B.Check("gas force at full extension = charge x shaft area", Gas0, S.Spec.GasChargePa * S.Damper.RodAreaM2 * (1 - 1e-9),
		S.Spec.GasChargePa * S.Damper.RodAreaM2 * (1 + 1e-9), "N", "F = p A_rod");
	B.Printf("  gas force at full stroke %.0f N (20 C), %.0f N (80 C oil)", (S.GasPressurePa(S.Spec.StrokeM, T20) - KAtmPa) * S.Damper.RodAreaM2,
		(S.GasPressurePa(S.Spec.StrokeM, CelsiusToK(80.0)) - KAtmPa) * S.Damper.RodAreaM2);

	B.Section("static force vs stroke (20 C)");
	B.Printf("  %8s %10s %8s %10s %10s", "x mm", "spring N", "gas N", "bumper N", "total N");
	for (double X = 0.0; X <= S.Spec.StrokeM * 1e3 + 1e-9; X += 12.0)
	{
		FRearShockState St;
		St.OilTempK = T20;
		const FRearShockForce F = S.Force(St, X * KMmToM, 0.0);
		B.Printf("  %8.0f %10.0f %8.0f %10.0f %10.0f", X, F.SpringN, F.GasN, F.BumperN, F.SpringN + F.GasN + F.BumperN);
	}
	B.Printf("  bump rubber: Shore %.0fA -> E = %.1f MPa (Gent 1958); %.0f / %.0f / %.0f N at 4 / 8 / 12 mm squash",
		S.Spec.Bumper.ShoreA, S.Bumper.YoungPa * 1e-6, S.Bumper.ForceAt(S.Spec.Bumper.ContactTravelM + 4e-3),
		S.Bumper.ForceAt(S.Spec.Bumper.ContactTravelM + 8e-3), S.Bumper.ForceAt(S.Spec.Bumper.ContactTravelM + 12e-3));
	B.Check("Gent hardness law at 50 Shore A", ShoreAToYoungPa(50.0) * 1e-6, 2.0, 2.6, "MPa", "Gent 1958: 50 A rubber ~2.3 MPa");

	B.Section("rider sag (with the mean link ratio; the chassis's linkage gives the real one)");
	const double LR = MeanLinkRatio(S);
	const double ShockLoad = BenchRef::RearStaticLoadN() / LR;
	const double X = SolveBisect([&](double Xs) { return StaticForce(S, Xs, T20) - ShockLoad; }, 0.0, S.Spec.StrokeM);
	B.Printf("  rear static load %.0f N, mean link ratio %.3f -> shock carries %.0f N at %.1f mm stroke = %.0f mm at the wheel",
		BenchRef::RearStaticLoadN(), LR, ShockLoad, X * 1e3, X / LR * 1e3);
	B.Printf("  (OSM 2027 p.10-3: race sag 90-100 mm. A mean ratio understates sag: a rising-rate link moves the wheel");
	B.Printf("   more per mm of shock near the top, where sag sits. The chassis's sag bench does it with the real linkage.)");
}

DABIKE_BENCH(SuspShockDyno, "shockdyno", "shock damping force vs shaft speed: LSC, HSC, rebound clickers; table vs full solve")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::ShockBenchDetail;
	const FRearShock& Ref = ReferenceShock();
	const double T20 = CelsiusToK(20.0);
	const double LR = MeanLinkRatio(Ref);
	const double Speeds[] = { 0.02, 0.05, 0.1, 0.2, 0.3, 0.5, 1.0, 1.5, 2.0, 3.0 };
	const int MaxReb = Ref.Spec.Damper.Piston.Needle.MaxClicks;
	const int MaxLsc = Ref.Spec.Damper.Base.Needle.MaxClicks;
	const double MaxHsc = Ref.Spec.Damper.Base.Compression.Poppet.AdjusterMaxTurns;
	const double StdReb = Ref.Spec.Damper.Piston.Needle.StandardClicks;
	const double StdLsc = Ref.Spec.Damper.Base.Needle.StandardClicks;
	const double StdHsc = Ref.Spec.Damper.Base.Compression.Poppet.AdjusterStandardTurns;

	FRearShock LscHard = Ref, LscSoft = Ref, HscHard = Ref, HscSoft = Ref, RebHard = Ref, RebSoft = Ref;
	LscHard.SetClickers(StdReb, 0.0, StdHsc);
	LscSoft.SetClickers(StdReb, MaxLsc, StdHsc);
	HscHard.SetClickers(StdReb, StdLsc, 0.0);
	HscSoft.SetClickers(StdReb, StdLsc, MaxHsc);
	RebHard.SetClickers(0.0, StdLsc, StdHsc);
	RebSoft.SetClickers(MaxReb, StdLsc, StdHsc);
	const auto D = [&](const FRearShock& S, double V) { return Damping(S, V, T20); };

	B.Section("damping force at the shaft, oil at 20 C (N); wheel speed = shaft / mean link ratio");
	B.Printf("  %6s %6s | %8s %8s %8s | %8s %8s | %8s %8s %8s", "shaft", "wheel", "LSC 0", "std", "LSC 20", "HSC 0", "HSC 2", "R 0", "R std", "R 30");
	for (double V : Speeds)
	{
		B.Printf("  %6.2f %6.2f | %8.0f %8.0f %8.0f | %8.0f %8.0f | %8.0f %8.0f %8.0f", V, V / LR, D(LscHard, V), D(Ref, V), D(LscSoft, V),
			D(HscHard, V), D(HscSoft, V), -D(RebHard, -V), -D(Ref, -V), -D(RebSoft, -V));
	}
	B.Printf("  (standard: rebound %.0f of %d clicks out, LSC %.0f of %d, HSC %.3f of %.0f turns; OSM 2027 p.2-6, 2-7)",
		StdReb, MaxReb, StdLsc, MaxLsc, StdHsc, MaxHsc);

	B.Section("inside the valves at standard settings (20 C)");
	const FOilProps P20 = Ref.Damper.Oil.PropsAt(T20);
	B.Printf("  %6s | %9s %9s | %9s %9s %9s %8s | %9s %9s | %9s", "shaft", "pist kPa", "lift mm", "base kPa", "lift mm", "HSC mm", "bleed %",
		"reb kPa", "lift mm", "low kPa");
	for (double V : Speeds)
	{
		const FValveFlow Pc = Ref.Damper.Piston.Solve(true, Ref.Damper.AnnulusAreaM2 * V, P20);
		const FValveFlow Bc = Ref.Damper.Base.Solve(true, Ref.Damper.RodAreaM2 * V, P20);
		const FValveFlow Pr = Ref.Damper.Piston.Solve(false, Ref.Damper.AnnulusAreaM2 * V, P20);
		const FDamperForce F = Ref.Damper.ForceFromDrops(V, Pc.PressurePa, Bc.PressurePa, Ref.GasPressurePa(0.5 * Ref.Spec.StrokeM, T20), KAtmPa);
		B.Printf("  %6.2f | %9.0f %9.3f | %9.0f %9.3f %9.3f %8.0f | %9.0f %9.3f | %9.0f", V, Pc.PressurePa * 1e-3, Pc.StackLiftM * 1e3,
			Bc.PressurePa * 1e-3, Bc.StackLiftM * 1e3, Bc.PoppetLiftM * 1e3, 100.0 * Bc.BleedFlowM3s / (Ref.Damper.RodAreaM2 * V),
			Pr.PressurePa * 1e-3, Pr.StackLiftM * 1e3, F.LowSidePa * 1e-3);
	}
	// Stress: compression to the top of the landing zone, rebound to the fastest spring-driven extension.
	const double VCompMax = 4.6 * LR;
	// Spring + gas at full stroke (the bump rubber acts only over its last 12 mm).
	const double FullStatic = Ref.Spring.ForceAt(Ref.Spec.SpringPreloadM + Ref.Spec.StrokeM)
		+ (Ref.GasPressurePa(Ref.Spec.StrokeM, T20) - KAtmPa) * Ref.Damper.RodAreaM2;
	const double VRebMax = SolveBisect([&](double V) { return -D(Ref, -V) - FullStatic; }, 0.01, 10.0);
	const FValveFlow PcTop = Ref.Damper.Piston.Solve(true, Ref.Damper.AnnulusAreaM2 * VCompMax, P20);
	const FValveFlow BcTop = Ref.Damper.Base.Solve(true, Ref.Damper.RodAreaM2 * VCompMax, P20);
	const FValveFlow PrTop = Ref.Damper.Piston.Solve(false, Ref.Damper.AnnulusAreaM2 * VRebMax, P20);
	const double SComp = Ref.Damper.Piston.CompressionStack.ClampStressAt(PcTop.StackPressurePa);
	const double SBase = Ref.Damper.Base.CompressionStack.ClampStressAt(BcTop.StackPressurePa);
	const double SReb = Ref.Damper.Piston.ReboundStack.ClampStressAt(PrTop.StackPressurePa);
	const double Stress = std::max({ SComp, SBase, SReb });
	B.Printf("  peak shim stress: piston compression %.0f MPa and base %.0f MPa at %.2f m/s shaft (4.6 m/s wheel);", SComp * 1e-6, SBase * 1e-6, VCompMax);
	B.Printf("  piston rebound %.0f MPa at %.2f m/s, where rebound damping meets spring + gas at full stroke", SReb * 1e-6, VRebMax);
	B.Check("highest shim clamp stress", Stress * 1e-6, 0.0, 1600.0, "MPa", "below the ~1600-2000 MPa yield of hardened shim steel [typical, confirm]");

	B.Section("the table against the full solve");
	double WorstErr = 0.0, WorstT = 0.0, WorstV = 0.0;
	for (double TC : { -10.0, 25.0, 45.0, 65.0, 95.0 })
	{
		for (double V : { 0.013, 0.07, 0.33, 0.9, 2.2 })
		{
			for (double Sgn : { 1.0, -1.0 })
			{
				double Tp = 0.0, Tb = 0.0, Sp = 0.0, Sb = 0.0;
				Ref.Damper.DropsAt(Sgn * V, CelsiusToK(TC), Tp, Tb);
				Ref.Damper.SolveDrops(Sgn * V, CelsiusToK(TC), Sp, Sb);
				const double Ft = Tp * Ref.Damper.AnnulusAreaM2 + Tb * Ref.Damper.RodAreaM2;
				const double Fs = Sp * Ref.Damper.AnnulusAreaM2 + Sb * Ref.Damper.RodAreaM2;
				const double Err = std::fabs(Ft - Fs) / std::max(Fs, 1.0);
				if (Err > WorstErr)
				{
					WorstErr = Err;
					WorstT = TC;
					WorstV = Sgn * V;
				}
			}
		}
	}
	B.Printf("  worst case at %.0f C, %.3f m/s", WorstT, WorstV);
	B.Check("worst table error vs the full solve", WorstErr * 100.0, 0.0, 2.0, "%", "the per-step lookup must match the solve");

	B.Section("against the published targets, at the wheel through the mean link ratio");
	const double Mr = BenchRef::RearSprungKg();
	const double LoadShock = BenchRef::RearStaticLoadN() / LR;
	const double SagX = SolveBisect([&](double Xs) { return StaticForce(Ref, Xs, T20) - LoadShock; }, 0.0, Ref.Spec.StrokeM);
	const double KShock = (StaticForce(Ref, SagX + 2e-3, T20) - StaticForce(Ref, SagX - 2e-3, T20)) / 4e-3;
	const double KWheel = KShock * LR * LR;
	const double CcritShaft = 2.0 * std::sqrt(KWheel * Mr) / (LR * LR);
	const double Vlow = 0.25 * LR;                        // 0.25 m/s at the wheel
	const double ZetaR = -D(Ref, -Vlow) / Vlow / CcritShaft;
	const double ZetaC = D(Ref, Vlow) / Vlow / CcritShaft;
	B.Printf("  rear sprung %.0f kg, wheel rate %.1f N/mm at sag; critical damping %.0f N s/m at the shaft", Mr, KWheel * 1e-3, CcritShaft);
	B.Printf("  at %.2f m/s shaft (0.25 m/s wheel): rebound damping ratio %.2f, compression %.2f", Vlow, ZetaR, ZetaC);
	B.Check("rebound damping ratio at low speed", ZetaR, 0.5, 1.0, "", "Restackor: ~0.7 at every stroke depth");
	B.Check("rebound / compression at low speed", ZetaR / ZetaC, 1.5, 4.0, "", "rebound well above compression (Restackor ~2.25:1) [typical, confirm]");
	const double LowComp = (D(Ref, Vlow) + FrictionForce(Ref.Spec.Friction, Vlow, 0.0)) * LR;
	B.Check("compression at the wheel (0.25 m/s, with seal drag) / rear static load", LowComp / BenchRef::RearStaticLoadN(), 0.0, 1.0, "",
		"Restackor: low-speed force below the bike's weight");
	const double High = D(Ref, 5.0 * LR);
	const double Spring75 = StaticForce(Ref, 0.75 * Ref.Spec.StrokeM, T20);
	B.Printf("  compression damping at 5 m/s wheel (%.2f m/s shaft) %.0f N; static force at 75 %% stroke %.0f N", 5.0 * LR, High, Spring75);
	B.Check("compression damping at 5 m/s wheel / spring force at 75 % stroke", High / Spring75, 0.5, 1.5, "",
		"Restackor: above ~5 m/s damping roughly matches the spring force");
	B.Check("LSC matters at low speed: hard / soft at 0.05 m/s", D(LscHard, 0.05) / D(LscSoft, 0.05), 1.3, 50.0, "", "the needle is the low-speed adjuster");
	B.Check("LSC matters little at 1.5 m/s: hard / soft", D(LscHard, 1.5) / D(LscSoft, 1.5), 1.0, 1.2, "", "at speed the stacks carry the flow");
	const double HscHigh = D(HscHard, 1.5) / D(HscSoft, 1.5);
	const double HscLow = D(HscHard, 0.05) / D(HscSoft, 0.05);
	B.Printf("  HSC hard / soft: %.2f at 0.05 m/s, %.2f at 1.5 m/s", HscLow, HscHigh);
	B.Check("HSC acts at speed, not at low speed", HscHigh - HscLow, 0.05, 2.0, "", "Penske/KYB: the high-speed adjuster is a preloaded blow-off");
	const FDamperForce Land = Ref.Damper.Force(4.6 * LR, T20, Ref.GasPressurePa(0.75 * Ref.Spec.StrokeM, T20), KAtmPa);
	B.Check("no cavitation through the landing zone (4.6 m/s wheel)", Land.LowSidePa * 1e-3, Ref.Spec.Damper.Oil.GasReleasePressurePa * 1e-3, 1.0e6, "kPa",
		"the reservoir charge keeps the shaft side above gas release");
}

DABIKE_BENCH(SuspCavitation, "cavitation", "shock: low-side pressure vs speed and nitrogen charge; the runtime clamp vs a flow-split solve")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::ShockBenchDetail;
	const FRearShock& S = ReferenceShock();
	const double T20 = CelsiusToK(20.0);
	const double Mid = 0.5 * S.Spec.StrokeM;
	const FOilProps P20 = S.Damper.Oil.PropsAt(T20);

	B.Section("compression: pressure on the shaft side of the piston (kPa absolute) by nitrogen charge");
	const double Charges[] = { 0.0, 300.0e3, 600.0e3, S.Spec.GasChargePa, 1400.0e3 };
	B.Printf("  %8s | %10s %10s %10s %10s %10s", "shaft", "0 bar", "3 bar", "6 bar", "9.8 bar", "14 bar");
	double FirstCavStd = 0.0;
	for (double V : { 0.1, 0.3, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 4.0 })
	{
		double Low[5];
		for (int I = 0; I < 5; ++I)
		{
			FRearShock G = S;
			G.Spec.GasChargePa = Charges[I];
			double Dp = 0.0, Db = 0.0;
			S.Damper.DropsAt(V, T20, Dp, Db);
			Low[I] = S.Damper.ForceFromDrops(V, Dp, Db, G.GasPressurePa(Mid, T20), KAtmPa).LowSidePa;
			if (I == 3 && FirstCavStd == 0.0 && Low[I] < S.Spec.Damper.Oil.GasReleasePressurePa)
			{
				FirstCavStd = V;
			}
		}
		B.Printf("  %8.2f | %10.0f %10.0f %10.0f %10.0f %10.0f", V, Low[0] * 1e-3, Low[1] * 1e-3, Low[2] * 1e-3, Low[3] * 1e-3, Low[4] * 1e-3);
	}
	B.Printf("  (negative = the oil would be in tension: it cannot be; the shaft side fills with released gas and vapour)");
	if (FirstCavStd > 0.0)
	{
		B.Printf("  at the standard charge the shaft side first drops below 1 atm (gas release) at %.1f m/s shaft = %.1f m/s at the wheel",
			FirstCavStd, FirstCavStd / (S.Spec.StrokeM / BenchRef::KRearWheelTravelM));
	}

	B.Section("force when it cavitates: the per-step model vs a flow split on the full valve solves (no charge, 20 C)");
	// Full split: the shaft side holds the vapour pressure; the compression chamber's
	// pressure p_c makes piston flow + base flow = A_piston v.
	FRearShock Flat = S;
	Flat.Spec.GasChargePa = 0.0;
	double WorstRel = 0.0;
	B.Printf("  %8s %14s %14s %14s %10s", "shaft", "no split N", "per-step N", "full split N", "diff %");
	for (double V : { 1.5, 2.0, 3.0, 4.0 })
	{
		const double Pres = Flat.GasPressurePa(Mid, T20);
		const double Floor = S.Spec.Damper.VapourPressurePa;
		double Dp = 0.0, Db = 0.0;
		S.Damper.SolveDrops(V, T20, Dp, Db);
		const FDamperForce Simple = S.Damper.ForceFromDrops(V, Dp, Db, Pres, KAtmPa);
		if (!Simple.bCavitating)
		{
			continue;
		}
		const FDamperForce Runtime = S.Damper.Force(V, T20, Pres, KAtmPa);
		const double Qtot = S.Damper.PistonAreaM2 * V;
		const double Pc = SolveBisect([&](double P)
		{
			return ValveFlowAt(S.Damper.Piston, true, P - Floor, P20) + ValveFlowAt(S.Damper.Base, true, P - Pres, P20) - Qtot;
		}, Pres, Pres + 2.0e7, 1.0, 60);
		const double Split = Pc * S.Damper.PistonAreaM2 - Floor * S.Damper.AnnulusAreaM2 - KAtmPa * S.Damper.RodAreaM2;
		if (V <= 3.0)
		{
			WorstRel = std::max(WorstRel, std::fabs(Runtime.TotalN - Split) / Split);   // up to 7 m/s at the wheel
		}
		B.Printf("  %8.2f %14.0f %14.0f %14.0f %10.2f", V, Simple.TotalN, Runtime.TotalN, Split, 100.0 * (Runtime.TotalN - Split) / Split);
	}
	B.Printf("  (at 4 m/s the base valve runs at 4x the table's top speed and is extrapolated as v^2; shown, not checked)");
	B.Check("per-step force vs flow-split on the full solves, while cavitating (to 3 m/s)", WorstRel * 100.0, 0.0, 2.0, "%",
		"the per-step model gets the force right when the oil column breaks");
}
