// ForkBench.cpp — the fork's benches: springs (forkspring) and the damper dyno (forkdyno).
// What they print and check is quoted in docs/bike/Suspension.md section 7.

#include "Bike/Suspension/ForkLeg.h"
#include "Bike/Suspension/SuspensionBenchRef.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension::ForkBenchDetail
{
	/** The bench's fork: derived once, reused by both benches. */
	const FForkLeg& ReferenceLeg()
	{
		static const FForkLeg Leg = []
		{
			FForkLeg L;
			L.Derive();
			return L;
		}();
		return Leg;
	}

	double StaticPairForce(const FForkLeg& Leg, double TravelM, double TempK)
	{
		FForkLegState S;
		S.OilTempK = TempK;
		const FForkLegForce F = Leg.Force(S, TravelM, 0.0);
		return 2.0 * (F.SpringN + F.AirN + F.CartridgeStaticN + F.TopOutN);
	}
}

DABIKE_BENCH(SuspForkSpring, "forkspring", "fork leg: coil spring, trapped air at three oil levels, compensator, static force vs travel")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::ForkBenchDetail;
	const FForkLeg& Leg = ReferenceLeg();
	const FCoilSpring& Sp = Leg.Spring;
	const double T20 = CelsiusToK(20.0);

	B.Section("coil spring, as drawn");
	B.Printf("  rate %.2f N/mm, free %.1f mm, wire %.2f mm, mean coil %.1f mm (OD %.1f, ID %.1f)",
		Sp.Spec.RateNPerM * 1e-3, Sp.Spec.FreeLengthM * 1e3, Sp.Spec.WireDiameterM * 1e3, Sp.Spec.MeanCoilDiameterM * 1e3,
		(Sp.Spec.MeanCoilDiameterM + Sp.Spec.WireDiameterM) * 1e3, (Sp.Spec.MeanCoilDiameterM - Sp.Spec.WireDiameterM) * 1e3);
	B.Printf("  active coils %.2f, total %.2f, pitch %.2f mm, solid %.1f mm, mass %.3f kg (moving %.3f kg), surge %.0f Hz",
		Sp.ActiveCoils, Sp.TotalCoils, Sp.PitchM * 1e3, Sp.SolidLengthM * 1e3, Sp.MassKg, Sp.EffectiveMassKg, Sp.SurgeHz);
	const double FullDeflection = Leg.Spec.SpringPreloadM + Leg.Spec.TravelM;
	const double RateBack = Sp.Spec.ShearModulusPa * std::pow(Sp.Spec.WireDiameterM, 4) / (8.0 * std::pow(Sp.Spec.MeanCoilDiameterM, 3) * Sp.ActiveCoils);
	B.Check("rate from the drawn coil, G d^4 / (8 D^3 n)", RateBack * 1e-3, 4.6999, 4.7001, "N/mm", "OSM 2027 p.10-3: 4.7 N/mm");
	B.Check("coil-bind margin at full travel", (Sp.BindDeflectionM - FullDeflection) * 1e3, 1.0, 1.0e3, "mm", "must not go solid inside the 310 mm travel [manual]");
	B.Check("wire shear stress at full travel / allowable", Sp.ShearStressAt(FullDeflection) / Sp.AllowableShearPa, 0.0, 1.0,
		"", "Shigley Table 10-6: 75 % of Sut, Cr-Si set removed");
	B.Check("surge frequency", Sp.SurgeHz, 40.0, 1.0e3, "Hz", "well above the 1-3 Hz ride and 10-20 Hz wheel hop");

	B.Section("static force per leg vs travel (20 C, standard 275 cm3 outer-chamber oil)");
	B.Printf("  %8s %10s %10s %12s %10s %10s %12s", "x mm", "spring N", "air N", "compens. N", "top-out N", "leg N", "air bar abs");
	for (double X = 0.0; X <= 310.0001; X += 31.0)
	{
		FForkLegState S;
		S.OilTempK = T20;
		const FForkLegForce F = Leg.Force(S, X * KMmToM, 0.0);
		B.Printf("  %8.0f %10.1f %10.1f %12.1f %10.1f %10.1f %12.3f", X, F.SpringN, F.AirN, F.CartridgeStaticN, F.TopOutN,
			F.SpringN + F.AirN + F.CartridgeStaticN + F.TopOutN, F.AirPressurePa / KBarToPa);
	}
	{
		FForkLegState S;
		S.OilTempK = T20;
		B.Check("spring force at full extension = rate x preload", Leg.Force(S, 0.0, 0.0).SpringN, 4.7e3 * 5e-3 - 1e-9, 4.7e3 * 5e-3 + 1e-9, "N", "k x preload");
	}

	B.Section("oil level: the air spring at the end of the stroke (the classic tuning trick)");
	B.Printf("  %10s %12s %12s %12s %12s %12s", "oil cm3", "air top cm3", "F@250 mm", "F@280 mm", "F@300 mm", "F@310 mm");
	double ForceAtMax = 0.0, ForceAtStd = 0.0, ForceAtMin = 0.0;
	for (double Oil : { Leg.Spec.OuterOilMinM3, Leg.Spec.AirGap.OilVolumeM3, Leg.Spec.OuterOilMaxM3 })
	{
		FAirGapSpec G = Leg.Spec.AirGap;
		G.OilVolumeM3 = Oil;
		const double F310 = AirGapForce(G, 0.310, T20).ForceN;
		B.Printf("  %10.0f %12.1f %12.1f %12.1f %12.1f %12.1f", Oil / KCcToM3, AirGapVolumeAtTopOut(G, T20) / KCcToM3,
			AirGapForce(G, 0.250, T20).ForceN, AirGapForce(G, 0.280, T20).ForceN, AirGapForce(G, 0.300, T20).ForceN, F310);
		if (Oil == Leg.Spec.OuterOilMaxM3) { ForceAtMax = F310; }
		if (Oil == Leg.Spec.OuterOilMinM3) { ForceAtMin = F310; }
		if (Oil == Leg.Spec.AirGap.OilVolumeM3) { ForceAtStd = F310; }
	}
	{
		FAirGapSpec G = Leg.Spec.AirGap;
		G.OilVolumeM3 = Leg.Spec.OuterOilMaxM3;
		B.Check("air left at full travel with the manual's maximum oil", AirGapForce(G, Leg.Spec.TravelM, T20).AirVolumeM3 / KCcToM3, 20.0, 1.0e4,
			"cm3", "OSM 2027 p.4-55 allows up to 365 cm3: the leg must not lock");
	}
	B.Check("more oil, more bottoming force (max / min oil at 310 mm)", ForceAtMax / ForceAtMin, 1.2, 10.0, "", "oil level is the bottoming adjuster");
	B.Printf("  standard oil at full travel: %.0f N per leg of air spring", ForceAtStd);
	B.Printf("  polytropic index: n = 1.0 gives %.0f N, n = 1.4 gives %.0f N at 310 mm (n = %.1f used)",
		[&] { FAirGapSpec G = Leg.Spec.AirGap; G.PolytropicIndex = 1.0; return AirGapForce(G, 0.310, T20).ForceN; }(),
		[&] { FAirGapSpec G = Leg.Spec.AirGap; G.PolytropicIndex = 1.4; return AirGapForce(G, 0.310, T20).ForceN; }(),
		Leg.Spec.AirGap.PolytropicIndex);
	B.Printf("  oil at 60 C instead of 20 C: air at top-out %.1f cm3 (oil swells), force at 300 mm %.0f N (was %.0f)",
		AirGapVolumeAtTopOut(Leg.Spec.AirGap, CelsiusToK(60.0)) / KCcToM3,
		AirGapForce(Leg.Spec.AirGap, 0.300, CelsiusToK(60.0)).ForceN, AirGapForce(Leg.Spec.AirGap, 0.300, T20).ForceN);

	B.Section("the damper (cartridge) oil level: why it is not the air spring");
	{
		// The cartridge is filled to 145-148 mm below its top, extended; screwing in the base
		// valve pushes the compensator and ~10 cm3 overflows. Its job is a cartridge full of
		// oil with no air (air in the cartridge is a soft spring in series with the valves).
		const double CartArea = Leg.Damper.PistonAreaM2;
		const double DeltaV = (Leg.Spec.DamperOilLevelMaxM - Leg.Spec.DamperOilLevelMinM) * CartArea;
		const double CompMm = DeltaV / Leg.CompensatorAreaM2 * 1e3;
		const double RodN = Leg.Spec.CompensatorRateNPerM * (DeltaV / Leg.CompensatorAreaM2) / Leg.CompensatorAreaM2 * Leg.Damper.RodAreaM2;
		B.Printf("  145 vs 148 mm in a %.0f mm cartridge: %.2f cm3; if it all stayed in, the compensator would sit %.1f mm deeper: %.1f N on the rod",
			Leg.Spec.Damper.BoreM * 1e3, DeltaV / KCcToM3, CompMm, RodN);
		B.Check("the damper fill level's effect on the leg's static force", RodN, 0.0, 10.0, "N",
			"OSM 2027 p.4-50: 145-148 mm; it fills the cartridge, the outer chamber's oil sets the air spring");
	}

	B.Section("the pair on the bike");
	// The axle load is vertical; along a fork raked at 27 deg only W cos(rake) compresses it
	// (the rest bends the fork and loads the bushings).
	const double Load = BenchRef::FrontStaticLoadN() * std::cos(BenchRef::KRakeRad);
	const double Sag = SolveBisect([&](double X) { return StaticPairForce(Leg, X, T20) - Load; }, 0.0, Leg.Spec.TravelM);
	B.Printf("  front static load %.0f N (%.0f kg bike + %.0f kg rider, %.0f %% on the front), %.0f N along the fork -> it sinks %.0f mm (%.0f %% of travel)",
		BenchRef::FrontStaticLoadN(), BenchRef::KBikeWetMassKg, BenchRef::KRiderMassKg, BenchRef::KFrontShare * 100.0, Load, Sag * 1e3,
		Sag / Leg.Spec.TravelM * 100.0);
	B.Check("front rider sag, share of travel", Sag / Leg.Spec.TravelM, 0.15, 0.35, "",
		"setup practice: front rider sag roughly 20-30 % of travel [typical, confirm]");
	B.Printf("  pair static force at 75 %% travel %.0f N, at full travel %.0f N", StaticPairForce(Leg, 0.75 * Leg.Spec.TravelM, T20),
		StaticPairForce(Leg, Leg.Spec.TravelM, T20));
}

DABIKE_BENCH(SuspForkDyno, "forkdyno", "fork leg damping force vs shaft speed at min/std/max clickers; table vs full solve")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::ForkBenchDetail;
	const FForkLeg& Ref = ReferenceLeg();
	const double T20 = CelsiusToK(20.0);
	const double Speeds[] = { 0.05, 0.1, 0.2, 0.3, 0.5, 1.0, 2.0, 3.0, 4.0, 5.0 };
	const int MaxC = Ref.Spec.Damper.Base.Needle.MaxClicks;
	const int StdC = Ref.Spec.Damper.Base.Needle.StandardClicks;
	const int MaxR = Ref.Spec.Damper.Piston.Needle.MaxClicks;
	const int StdR = Ref.Spec.Damper.Piston.Needle.StandardClicks;

	FForkLeg Hard = Ref, Soft = Ref;
	Hard.SetClickers(0.0, 0.0);
	Soft.SetClickers(MaxC, MaxR);
	const auto Damping = [&](const FForkLeg& L, double V) { return L.Damper.Force(V, T20, KAtmPa + 3.0e5, KAtmPa).DampingN; };

	B.Section("damping force per leg, oil at 20 C (N; clicks out from fully in)");
	B.Printf("  %7s | %9s %9s %9s | %9s %9s %9s", "v m/s", "C 0", "C std", "C max", "R 0", "R std", "R max");
	for (double V : Speeds)
	{
		B.Printf("  %7.2f | %9.1f %9.1f %9.1f | %9.1f %9.1f %9.1f", V, Damping(Hard, V), Damping(Ref, V), Damping(Soft, V),
			-Damping(Hard, -V), -Damping(Ref, -V), -Damping(Soft, -V));
	}
	B.Printf("  (compression std = %d out of %d, rebound std = %d out of %d; OSM 2027 p.2-6, 3-30)", StdC, MaxC, StdR, MaxR);

	B.Section("inside the valves at standard clickers (20 C)");
	// Rebound strokes are driven by the spring: the fastest the leg can extend is where the
	// rebound damping equals the leg's static force at full travel. Stress is checked to there.
	const double FullStatic = 0.5 * StaticPairForce(Ref, Ref.Spec.TravelM, T20);
	const double VRebMax = SolveBisect([&](double V) { return -Damping(Ref, -V) - FullStatic; }, 0.01, 10.0);
	B.Printf("  %7s | %10s %10s %10s %10s | %10s %10s %10s", "v m/s", "base kPa", "base lift", "bleed %", "mid kPa", "reb kPa", "reb lift", "bleed %");
	const FOilProps P20 = Ref.Damper.Oil.PropsAt(T20);
	for (double V : Speeds)
	{
		const FValveFlow Bc = Ref.Damper.Base.Solve(true, Ref.Damper.RodAreaM2 * V, P20);
		const FValveFlow Mc = Ref.Damper.Piston.Solve(true, Ref.Damper.AnnulusAreaM2 * V, P20);
		const FValveFlow Mr = Ref.Damper.Piston.Solve(false, Ref.Damper.AnnulusAreaM2 * V, P20);
		B.Printf("  %7.2f | %10.1f %8.3fmm %10.0f %10.1f | %10.1f %8.3fmm %10.0f", V, Bc.PressurePa * 1e-3, Bc.StackLiftM * 1e3,
			100.0 * Bc.BleedFlowM3s / (Ref.Damper.RodAreaM2 * V), Mc.PressurePa * 1e-3, Mr.PressurePa * 1e-3, Mr.StackLiftM * 1e3,
			100.0 * Mr.BleedFlowM3s / (Ref.Damper.AnnulusAreaM2 * V));
	}
	const FValveFlow BaseTop = Ref.Damper.Base.Solve(true, Ref.Damper.RodAreaM2 * 5.0, P20);
	const FValveFlow RebTop = Ref.Damper.Piston.Solve(false, Ref.Damper.AnnulusAreaM2 * VRebMax, P20);
	const double BaseStress = Ref.Damper.Base.CompressionStack.ClampStressAt(BaseTop.StackPressurePa);
	const double RebStress = Ref.Damper.Piston.ReboundStack.ClampStressAt(RebTop.StackPressurePa);
	B.Printf("  base stack cracks at %.1f kPa, mid rebound stack at %.1f kPa", Ref.Damper.Base.CompressionStack.CrackPressurePa * 1e-3,
		Ref.Damper.Piston.ReboundStack.CrackPressurePa * 1e-3);
	B.Printf("  fastest spring-driven rebound: %.2f m/s (rebound damping = %.0f N, the leg's static force at full travel)", VRebMax, FullStatic);
	B.Printf("  peak shim bending stress at the clamp: base %.0f MPa at 5 m/s, mid rebound %.0f MPa at %.2f m/s",
		BaseStress * 1e-6, RebStress * 1e-6, VRebMax);
	B.Check("highest shim clamp stress", std::max(BaseStress, RebStress) * 1e-6, 0.0, 1600.0, "MPa",
		"below the ~1600-2000 MPa yield of hardened shim steel [typical, confirm]");

	B.Section("the table against the full solve");
	double WorstErr = 0.0, WorstT = 0.0, WorstV = 0.0;
	for (double TC : { -10.0, 20.0, 30.0, 50.0, 70.0, 110.0 })
	{
		for (double V : { 0.03, 0.15, 0.7, 1.7, 3.3, 6.0 })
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
	B.Printf("  worst case at %.0f C, %.2f m/s (6 temperatures x 6 speeds x 2 directions, all between nodes)", WorstT, WorstV);
	B.Check("worst table error vs the full solve", WorstErr * 100.0, 0.0, 2.0, "%", "the per-step lookup must match the solve");

	B.Section("against the published targets (Restackor zones; damping ratios for the reference bike)");
	const double Mf = BenchRef::FrontSprungKg();
	// The pair's local rate at the rider's sag: coil, trapped air and compensator together.
	const double SagX = SolveBisect([&](double X) { return StaticPairForce(Ref, X, T20) - BenchRef::FrontStaticLoadN() * std::cos(BenchRef::KRakeRad); }, 0.0, Ref.Spec.TravelM);
	const double Kpair = (StaticPairForce(Ref, SagX + 5e-3, T20) - StaticPairForce(Ref, SagX - 5e-3, T20)) / 10e-3;
	const double Ccrit = 2.0 * std::sqrt(Kpair * Mf);
	const double Vlow = 0.2;
	const double ZetaR = 2.0 * -Damping(Ref, -Vlow) / Vlow / Ccrit;
	const double ZetaC = 2.0 * Damping(Ref, Vlow) / Vlow / Ccrit;
	B.Printf("  front sprung %.0f kg on %.1f N/mm (pair, local rate at %.0f mm sag): critical damping %.0f N s/m", Mf, Kpair * 1e-3, SagX * 1e3, Ccrit);
	B.Printf("  at %.1f m/s: rebound damping ratio %.2f, compression %.2f", Vlow, ZetaR, ZetaC);
	B.Check("rebound damping ratio at low speed", ZetaR, 0.5, 1.0, "", "Restackor: ~0.7, at least 0.707 to keep the chassis from resonating");
	B.Check("rebound / compression at low speed", ZetaR / ZetaC, 1.5, 4.0, "", "rebound well above compression (Restackor ~2.25:1) [typical, confirm]");
	const double LowComp = 2.0 * (Damping(Ref, 0.25) + FrictionForce(Ref.Spec.Friction, 0.25, 0.0)) / std::cos(BenchRef::KRakeRad);
	B.Check("compression (pair, with seal drag) at 0.25 m/s / front static load", LowComp / BenchRef::FrontStaticLoadN(), 0.0, 1.0, "",
		"Restackor: low-speed force below the bike's weight, so the fork settles under it");
	const double Spring75 = StaticPairForce(Ref, 0.75 * Ref.Spec.TravelM, T20);
	const double High = 2.0 * Damping(Ref, 5.0);
	B.Printf("  pair compression damping at 5 m/s %.0f N; pair static force at 75 %% travel %.0f N", High, Spring75);
	B.Check("compression damping at 5 m/s / spring force at 75 % travel", High / Spring75, 0.5, 1.5, "",
		"Restackor: above ~5 m/s damping roughly matches the spring force");
	B.Check("clickers matter at low speed: C hard / soft at 0.1 m/s", Damping(Hard, 0.1) / Damping(Soft, 0.1), 1.5, 50.0, "",
		"the needle is the low-speed adjuster");
	B.Check("clickers matter little at 4 m/s: C hard / soft", Damping(Hard, 4.0) / Damping(Soft, 4.0), 1.0, 1.35, "",
		"at landing speeds the stack carries the flow");
}
