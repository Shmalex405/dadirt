// Damper.h — the hydraulic damper shared by the fork cartridge and the shock.
//
// A cylinder full of oil, a piston on a rod, and a reservoir:
//
//          rod side (rebound chamber)   |  piston  |  compression chamber
//   rod -> =============================|==[P]=====|====================  -> base valve [B] -> reservoir
//
// Compressing at shaft speed v, the piston sweeps (A_piston - A_rod) v of oil
// through its own valve P, and the rod, entering, displaces A_rod v more, which
// must leave through the base valve B into the reservoir (the shock's nitrogen
// bladder, the fork cartridge's spring-loaded compensator). Rebounding, the
// flows reverse: P's rebound stack meters the rebound chamber, and B's check
// valve lets the rod's volume back in.
//
// Pressures follow from the reservoir:  compression: p_c = p_res + dp_B,
// p_r = p_c - dp_P;  rebound: p_c = p_res - dp_B, p_r = p_c + dp_P.  The force
// on the rod (positive pushing the ends apart, the library's convention):
//     F = (p_c - p_r) (A_piston - A_rod) + (p_c - p_outside) A_rod
// which is the damping, dp_P (A_p - A_r) + dp_B A_r, plus the reservoir's
// static push (p_res - p_outside) A_rod (the shock's "gas force").
//
// Cavitation: if the low-pressure side would fall below what the oil can hold
// (dissolved air comes out at ~1 atm absolute, the oil column breaks near its
// vapour pressure, ~0), the chamber fills with gas instead and the force from
// that side is lost. Force() holds the low side at the vapour pressure, re-splits
// the flow between the valves, and reports the margin to gas release.
//
// Runtime: the drops of both valves are tabulated against shaft speed and oil
// temperature for the current clicker settings (BuildTables, ~0.1 s); Force()
// is a bilinear lookup. The forkdyno/shockdyno benches check the table against
// the full equilibrium solve. docs/bike/Suspension.md section 6.

#pragma once

#include "Bike/Common/BikeCommon.h"
#include "Bike/Suspension/DamperValve.h"
#include "Bike/Suspension/SuspensionOil.h"

#include <vector>

namespace DaBike::Suspension
{
	struct FDamperSpec
	{
		const char* Name = "";
		double BoreM = 0.0;                   // the cylinder the piston runs in
		double RodDiameterM = 0.0;            // the shaft that enters it
		FValveSpec Piston;                    // on the rod: the fork's mid valve, the shock's main piston
		FValveSpec Base;                      // between cylinder and reservoir: base valve / reservoir valve
		FOilSpec Oil;
		/** Mineral oil's vapour pressure, below which the oil column breaks: < 1 Pa at
		 *  100 C (it never boils in a damper). [handbook] */
		double VapourPressurePa = 1.0;
	};

	/** One evaluation: where the force came from. */
	struct FDamperForce
	{
		double DampingN = 0.0;                // velocity-dependent: the valves
		double ReservoirN = 0.0;              // static push of the reservoir pressure on the rod
		double TotalN = 0.0;
		double PistonDropPa = 0.0;            // across the piston valve (magnitude)
		double BaseDropPa = 0.0;              // across the base valve (magnitude)
		double CompressionChamberPa = 0.0;    // absolute
		double ReboundChamberPa = 0.0;        // absolute
		double LowSidePa = 0.0;               // the lower of the two
		double GasReleaseMarginPa = 0.0;      // low side minus the gas release pressure (negative: aerating)
		bool bCavitating = false;             // low side clamped at the vapour pressure: force lost
		double PowerW = 0.0;                  // damping power turned into heat, >= 0
	};

	struct FDamper
	{
		FDamperSpec Spec;
		FOil Oil;
		FValve Piston;
		FValve Base;
		double PistonAreaM2 = 0.0;
		double RodAreaM2 = 0.0;
		double AnnulusAreaM2 = 0.0;

		// The tables: pressure drop of each valve against shaft speed (rows) and oil
		// temperature (columns), compression and rebound.
		std::vector<double> TableTempK;
		std::vector<double> TableNu;          // kinematic viscosity at each temperature: the interpolation weight
		std::vector<double> PistonDrop[2];    // [0] compression, [1] rebound; index T * NumSpeeds + v
		std::vector<double> BaseDrop[2];
		double BuildSeconds = 0.0;            // set by the bench, not here (no clocks in the library)

		/** Valves and oil from Spec, clickers at the manual's standard, tables built. */
		void Derive();
		/** Clicks out from fully in (piston needle, base needle) and the base poppet's
		 *  adjuster turns out (the shock's high-speed compression); rebuilds the tables. */
		void SetClickers(double PistonClicksOut, double BaseClicksOut, double BaseTurnsOut);
		void BuildTables();

		/** Table lookup (cheap, per step). V shaft speed, positive compressing. */
		void DropsAt(double V, double TempK, double& OutPistonPa, double& OutBasePa) const;
		/** The full equilibrium solve (bench). */
		void SolveDrops(double V, double TempK, double& OutPistonPa, double& OutBasePa) const;
		/** Force on the rod from given drops, with the reservoir and outside pressures absolute. */
		FDamperForce ForceFromDrops(double V, double PistonDropPa, double BaseDropPa, double ReservoirPa, double OutsidePa) const;
		/** Per-step: table drops, then ForceFromDrops; if the shaft side cavitates in
		 *  compression, the flow split between piston and base valve is solved on the
		 *  tables (the extra oil leaves through the base valve and raises p_c). */
		FDamperForce Force(double V, double TempK, double ReservoirPa, double OutsidePa) const;

		/** Table internals, shared by DropsAt and the cavitation split. */
		struct FTempWeight
		{
			int T0 = 0;
			double Weight = 0.0;
		};
		FTempWeight TempWeightAt(double TempK) const;
		/** One table's drop at a speed (>= 0), extrapolated as v^2 past KTableVMax. */
		double TableDrop(const std::vector<double>& Tab, const FTempWeight& W, double Speed) const;

		/** The speed axis: v = V0 (e^u - 1), u uniform, dense at low speed. Numerical. */
		static constexpr double KTableV0 = 0.02;          // m/s
		static constexpr double KTableVMax = 10.0;        // m/s; beyond it drops grow as v^2 (port-limited)
		static constexpr int KNumSpeeds = 96;
		/** Temperature axis: -20 C to 140 C every 10 K. Numerical. */
		static constexpr double KTableTMinK = 253.15;
		static constexpr double KTableTStepK = 10.0;
		static constexpr int KNumTemps = 17;
		static double TableSpeed(int I);
	};
}
