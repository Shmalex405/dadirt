// SuspensionHeatBench.cpp — a 30-minute moto: the oil warms, the damping fades.
// docs/bike/Suspension.md section 9.

#include "Bike/Suspension/ForkLeg.h"
#include "Bike/Suspension/RearShock.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension::HeatBenchDetail
{
	/** The test moto, as motion at each unit (a periodic whoops-and-braking-bumps drive):
	 *  body motion 1.5 Hz plus chatter 8 Hz about a working point. [typical, confirm]
	 *  Fork: 100 mm +- 50 mm at 1.5 Hz, +- 8 mm at 8 Hz. Shock: 45 mm +- 20 mm, +- 4 mm. */
	struct FDrive
	{
		double MeanM, SlowAmpM, FastAmpM, SlowHz, FastHz, SlowPhase, FastPhase;
		double Travel(double T) const
		{
			return MeanM + SlowAmpM * std::sin(2.0 * KPi * SlowHz * T + SlowPhase) + FastAmpM * std::sin(2.0 * KPi * FastHz * T + FastPhase);
		}
		double Speed(double T) const
		{
			return 2.0 * KPi * (SlowAmpM * SlowHz * std::cos(2.0 * KPi * SlowHz * T + SlowPhase) + FastAmpM * FastHz * std::cos(2.0 * KPi * FastHz * T + FastPhase));
		}
	};
	constexpr FDrive KForkDrive = { 0.100, 0.050, 0.008, 1.5, 8.0, 0.0, 0.7 };
	constexpr FDrive KShockDrive = { 0.045, 0.020, 0.004, 1.5, 8.0, 0.3, 1.1 };
	constexpr double KDrivePeriodS = 2.0;                // 3 slow and 16 fast cycles
	constexpr double KRoadSpeedMs = 12.0;                // 43 km/h average lap speed [typical, confirm]
	constexpr double KAmbientC = 25.0;
	constexpr double KSubstepHz = 960.0;                 // the bike's substep (README rule 8)

	/** Mean heat over one drive period at a temperature (both units). */
	template <typename TForceFn>
	double MeanPower(const FDrive& Drive, TForceFn&& PowerAt)
	{
		const int N = static_cast<int>(KDrivePeriodS * 480.0);
		double Sum = 0.0;
		for (int I = 0; I < N; ++I)
		{
			const double T = (I + 0.5) * KDrivePeriodS / N;
			Sum += PowerAt(Drive.Travel(T), Drive.Speed(T));
		}
		return Sum / N;
	}
}

DABIKE_BENCH(SuspDamperHeat, "damperheat", "30-minute moto: oil temperature rise and damping fade, fork leg and shock")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::HeatBenchDetail;

	FForkLeg Fork;
	Fork.Derive();
	FRearShock Shock;
	Shock.Derive();
	const double Ambient = CelsiusToK(KAmbientC);

	B.Section("the per-substep API for 10 s (RK4 stage weights, Step once per substep) vs the period-averaged heat");
	{
		FForkLegState S;
		S.OilTempK = Ambient;
		const double Dt = 1.0 / KSubstepHz;
		double EnergyJ = 0.0;
		for (int I = 0; I < static_cast<int>(10.0 * KSubstepHz); ++I)
		{
			const double T = I * Dt;
			// RK4 evaluates at t, twice at t + dt/2 and at t + dt; weights 1/6, 2/6, 2/6, 1/6.
			const double P0 = Fork.Force(S, KForkDrive.Travel(T), KForkDrive.Speed(T)).DampingPowerW;
			const double Pm = Fork.Force(S, KForkDrive.Travel(T + 0.5 * Dt), KForkDrive.Speed(T + 0.5 * Dt)).DampingPowerW;
			const double P1 = Fork.Force(S, KForkDrive.Travel(T + Dt), KForkDrive.Speed(T + Dt)).DampingPowerW;
			const double Avg = (P0 + 4.0 * Pm + P1) / 6.0;
			EnergyJ += Avg * Dt;
			Fork.Step(S, Avg, Ambient, KRoadSpeedMs, Dt);
		}
		const double Pbar = MeanPower(KForkDrive, [&](double X, double V) { FForkLegState St; St.OilTempK = Ambient; return Fork.Force(St, X, V).DampingPowerW; });
		B.Printf("  fork leg: %.1f J in 10 s at 960 Hz (%.2f W mean) vs %.2f W from the period average; oil %.3f K warmer",
			EnergyJ, EnergyJ / 10.0, Pbar, S.OilTempK - Ambient);
		B.Check("substep energy vs period-averaged power", EnergyJ / 10.0 / Pbar, 0.98, 1.02, "", "same heat either way");
		B.Check("temperature rise in 10 s = energy / capacity (cooling negligible)", (S.OilTempK - Ambient) / (EnergyJ / Fork.ThermalCapacityJPerK), 0.97, 1.0, "",
			"energy balance");
	}

	B.Section("a 30-minute moto (test drive in the source; ambient 25 C, 12 m/s average)");
	FForkLegState Fs;
	Fs.OilTempK = Ambient;
	FRearShockState Ss;
	Ss.OilTempK = Ambient;
	B.Printf("  %6s | %8s %9s %9s %9s | %8s %9s %9s %9s", "min", "fork C", "heat W", "C@0.3", "R@0.3", "shock C", "heat W", "C@0.3", "R@0.3");
	const double Block = KDrivePeriodS;
	double ForkC0 = 0.0, ForkR0 = 0.0, ShockC0 = 0.0, ShockR0 = 0.0, ForkC1 = 0.0, ForkR1 = 0.0, ShockC1 = 0.0, ShockR1 = 0.0;
	double ForkPower = 0.0, ShockPower = 0.0;
	for (int Blk = 0; Blk <= static_cast<int>(30.0 * 60.0 / Block); ++Blk)
	{
		const double Minutes = Blk * Block / 60.0;
		ForkPower = MeanPower(KForkDrive, [&](double X, double V) { return Fork.Force(Fs, X, V).DampingPowerW; });
		ShockPower = MeanPower(KShockDrive, [&](double X, double V) { return Shock.Force(Ss, X, V).DampingPowerW; });
		const double FC = Fork.Damper.Force(0.3, Fs.OilTempK, KAtmPa + 3.0e5, KAtmPa).DampingN;
		const double FR = -Fork.Damper.Force(-0.3, Fs.OilTempK, KAtmPa + 3.0e5, KAtmPa).DampingN;
		const double SC = Shock.Damper.Force(0.3, Ss.OilTempK, Shock.GasPressurePa(0.045, Ss.OilTempK), KAtmPa).DampingN;
		const double SR = -Shock.Damper.Force(-0.3, Ss.OilTempK, Shock.GasPressurePa(0.045, Ss.OilTempK), KAtmPa).DampingN;
		if (Blk == 0)
		{
			ForkC0 = FC; ForkR0 = FR; ShockC0 = SC; ShockR0 = SR;
		}
		ForkC1 = FC; ForkR1 = FR; ShockC1 = SC; ShockR1 = SR;
		const int WholeMinutes = static_cast<int>(std::lround(Minutes * 30.0));
		if (WholeMinutes % 75 == 0)                       // every 2.5 minutes
		{
			B.Printf("  %6.1f | %8.1f %9.1f %9.0f %9.0f | %8.1f %9.1f %9.0f %9.0f", Minutes, Fs.OilTempK - KZeroCelsiusK, ForkPower, FC, FR,
				Ss.OilTempK - KZeroCelsiusK, ShockPower, SC, SR);
		}
		Fork.Step(Fs, ForkPower, Ambient, KRoadSpeedMs, Block);
		Shock.Step(Ss, ShockPower, Ambient, KRoadSpeedMs, Block);
	}
	const double ForkRise = Fs.OilTempK - Ambient;
	const double ShockRise = Ss.OilTempK - Ambient;
	B.Printf("  fork leg: heat capacity %.0f J/K; shock %.0f J/K", Fork.ThermalCapacityJPerK, Shock.ThermalCapacityJPerK);
	B.Printf("  fade at 0.3 m/s after 30 min: fork compression %.0f %%, rebound %.0f %%; shock compression %.0f %%, rebound %.0f %%",
		100.0 * (ForkC1 / ForkC0 - 1.0), 100.0 * (ForkR1 / ForkR0 - 1.0), 100.0 * (ShockC1 / ShockC0 - 1.0), 100.0 * (ShockR1 / ShockR0 - 1.0));
	B.Check("fork leg oil rise after 30 min", ForkRise, 10.0, 45.0, "K",
		"an air fork's pressure rises ~6 psi in a race (MXA), ~+10 K in its gas; a coil leg's damping oil runs warmer [typical, confirm]");
	B.Check("shock oil rise after 30 min", ShockRise, 15.0, 80.0, "K",
		"shocks run hotter than forks (less air, more work per cm3 of oil); Fox: coolers take 39 K off a hot shock [vendor, confirm]");
	B.Check("hot oil fades the low-speed damping (fork rebound at 0.3 m/s, hot / cold)", ForkR1 / ForkR0, 0.3, 0.99, "", "viscosity falls with temperature");
	// Viscosity sensitivity against Restackor's measured oil swap: 5 wt -> 15 wt (about 3x the
	// viscosity) adds 42 % low-speed compression. Ours: the same 3x by temperature.
	{
		const double T40 = CelsiusToK(40.0);
		const double Nu3 = 3.0 * Fork.Damper.Oil.KinematicViscosityAt(T40);
		const double TCold = SolveBisect([&](double T) { return Fork.Damper.Oil.KinematicViscosityAt(T) - Nu3; }, CelsiusToK(-20.0), T40);
		const double Fk = Fork.Damper.Force(0.1, TCold, KAtmPa + 3.0e5, KAtmPa).DampingN / Fork.Damper.Force(0.1, T40, KAtmPa + 3.0e5, KAtmPa).DampingN;
		const double Sk = Shock.Damper.Force(0.1, TCold, Shock.GasPressurePa(0.045, TCold), KAtmPa).DampingN
			/ Shock.Damper.Force(0.1, T40, Shock.GasPressurePa(0.045, T40), KAtmPa).DampingN;
		B.Printf("  3x the viscosity (40 C -> %.0f C): compression at 0.1 m/s +%.0f %% (fork), +%.0f %% (shock)",
			TCold - KZeroCelsiusK, 100.0 * (Fk - 1.0), 100.0 * (Sk - 1.0));
		B.Check("low-speed compression gain for 3x viscosity (shock)", 100.0 * (Sk - 1.0), 15.0, 80.0, "%",
			"Restackor: 5 wt -> 15 wt oil adds 42 % low-speed compression (its sample damper)");
	}
	// Steady state: heat in = heat out.
	const double Area = KPi * Shock.Spec.Thermal.CoolingDiameterM * Shock.Spec.Thermal.CoolingLengthM;
	const double H = SurfaceHeatTransferCoeff(Shock.Spec.Thermal.CoolingDiameterM, Shock.Spec.Thermal.AirflowFraction * KRoadSpeedMs, Ss.OilTempK, Ambient, Shock.Spec.Thermal.Emissivity);
	B.Printf("  shock: h = %.1f W/(m2 K) over %.3f m2, %.1f W out vs %.1f W in at the end", H, Area, H * Area * ShockRise, ShockPower);
	B.Check("forced convection on a 60 mm cylinder at 3.6 m/s", H, 15.0, 60.0, "W/(m2 K)",
		"Churchill-Bernstein + radiation: tens of W/(m2 K) in a breeze (Incropera ch. 7)");
}
