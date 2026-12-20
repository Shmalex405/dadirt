// ForkLeg.h — one leg of the front fork, and the pair.
//
// The reference is the KYB 48 mm "Speed Sensitive System" coil fork of the 2027
// YZ250F (hardware shared with the YZ450F). Inside each leg (inverted: the 48 mm
// inner tube carries the axle and slides up into the outer tube in the clamps):
//
//   - the coil spring;
//   - the air trapped above the outer-chamber oil, compressed as the inner tube
//     slides in (SuspensionSprings.h, FAirGapSpec);
//   - the damping cartridge, a sealed tube of its own oil: the 25 mm mid valve on
//     the damper rod (rebound stack, compression check on a leaf spring, the
//     rebound clicker's needle in the hollow rod) and the base valve (compression
//     stack, rebound check, the compression clicker's needle); its rod's volume is
//     taken up by a spring-loaded compensator piston (KYB's "pressure spring"),
//     which also gives the cartridge a small static push;
//   - the top-out (rebound) spring that cushions full extension;
//   - the hydraulic oil lock over the last 35 mm: a collar on the cartridge enters
//     a cup at the axle and the trapped oil must squeeze out through a closing gap;
//   - seal drag, and bushing friction when the axle is pushed sideways.
//
// Sign convention (docs/bike/README.md): travel 0 at full extension, positive
// compressing; velocity positive compressing; force positive pushing the ends
// apart (it holds the bike up). docs/bike/Suspension.md section 7.

#pragma once

#include "Bike/Common/BikeCommon.h"
#include "Bike/Suspension/Damper.h"
#include "Bike/Suspension/SuspensionSprings.h"
#include "Bike/Suspension/SuspensionThermal.h"

namespace DaBike::Suspension
{
	/** The reference leg's valving (ForkLeg.cpp; every number tagged there). */
	FValveSpec ReferenceForkMidValve();
	FValveSpec ReferenceForkBaseValve();
	FDamperSpec ReferenceForkDamper();

	struct FForkLegSpec
	{
		const char* Name = "KYB 48 mm SSS coil fork leg (2027 YZ250F reference)";

		// --- travel and tubes ---
		double TravelM = 310.0 * KMmToM;                  // [manual, OSM 2027 p.2-6]
		double InnerTubeOuterDiameterM = 48.0 * KMmToM;    // [carry-over, magazine] Reference250 s.4: not printed in OSM 2027; same inner tubes as 2026
		double InnerTubeWallM = 1.5 * KMmToM;              // [typical, confirm] chromed steel tube
		double InnerTubeLengthM = 600.0 * KMmToM;          // [typical, confirm] for the hard-stop stiffness

		// --- the coil spring ---
		FCoilSpringSpec Spring = {
			4.7e3,                                         // N/m. [manual, OSM 2027 p.10-3] standard; options 4.5-5.1 N/mm (BR9-23141-20..-80)
			497.0 * KMmToM,                                // free length. [typical, confirm] OSM 2027 prints only the 492.0 mm limit (p.2-6); 2015 OSM: 497.0 new
			5.2 * KMmToM,                                  // wire. [typical, confirm] chosen so the full-travel stress stays inside Shigley's limit
			37.0 * KMmToM,                                 // mean coil diameter. [typical, confirm] OD 42 mm in a 45 mm tube, ID 32 mm over the 29 mm cartridge (Teknik)
		};
		double SpringPreloadM = 5.0 * KMmToM;              // [typical, confirm] spring compressed at full extension

		// --- the air above the outer-chamber oil ---
		FAirGapSpec AirGap = {
			1080.0 * KCcToM3,                              // sealed free volume. [derived, confirm] Suspension.md 7.3 (tubes, cartridge, spring)
			275.0 * KCcToM3,                               // [manual, OSM 2027 p.4-55, 10-2] outer chamber oil, standard
			48.0 * KMmToM,                                 // swept: the inner tube's outside
		};
		double OuterOilMinM3 = 260.0 * KCcToM3;            // [manual, OSM 2027 p.4-55, 10-2] adjustable 260-365 cm3 in 5 cm3 steps
		double OuterOilMaxM3 = 365.0 * KCcToM3;            // [manual, OSM 2027]

		// --- the damping cartridge ---
		FDamperSpec Damper = ReferenceForkDamper();
		double DamperOilVolumeM3 = 206.0 * KCcToM3;        // [derived] OSM 2027 p.4-49..4-51: 216 cm3 fill, ~10 cm3 overflows on assembly (481 total = 206 + 275)
		double DamperOilLevelMinM = 145.0 * KMmToM;        // [manual, OSM 2027 p.4-50] fill level below the top of the extended damper assembly
		double DamperOilLevelMaxM = 148.0 * KMmToM;        // [manual, OSM 2027 p.4-50]
		double CompensatorDiameterM = 30.0 * KMmToM;       // [typical, confirm] the pressure-spring piston in the base-valve housing
		double CompensatorRateNPerM = 22.0e3;              // [catalogue] Factory Connection, 2025 YZ450F: stock "pressure spring" 22 N/mm
		double CompensatorPreloadM = 10.0 * KMmToM;        // [typical, confirm]

		// --- top-out spring (inside the cartridge, cushions full extension) ---
		double TopOutRateNPerM = 8.0e3;                    // [typical, confirm]
		double TopOutLengthM = 15.0 * KMmToM;              // [typical, confirm] travel over which it acts

		// --- hydraulic oil lock (bottoming cone) ---
		double OilLockLengthM = 35.0 * KMmToM;             // [typical, confirm] BikeEngineering 3.4: last 30-40 mm
		double OilLockCupDiameterM = 26.0 * KMmToM;        // [typical, confirm]
		double OilLockClearanceStartM = 0.8 * KMmToM;      // [typical, confirm] radial gap at entry
		double OilLockClearanceEndM = 0.1 * KMmToM;        // [typical, confirm] radial gap at full travel (tapered collar)

		// --- friction ---
		FFrictionSpec Friction = {
			30.0,                                          // seal breakaway N per leg. [typical, confirm] BikeEngineering 3.4: 20-40 N
			22.0,                                          // sliding N. [typical, confirm] Schickhofer 2023 measured 22.25 N seal friction on a 50 mm MX shock
			5.0e-3,                                        // Stribeck velocity m/s [typical, confirm]
			0.05,                                          // bushing friction coefficient, PTFE-lined bush on oiled chrome. [typical, confirm] 0.02-0.08
		};
		double BushingOverlapAtTopOutM = 200.0 * KMmToM;   // [typical, confirm] between the two bushings at full extension
		double AxleBelowLowerBushingAtTopOutM = 330.0 * KMmToM; // [typical, confirm]

		// --- heat ---
		FThermalSpec Thermal = {
			481.0 * KCcToM3,                               // [manual, OSM 2027 p.2-6] 481 cm3 per leg in total
			1.3,                                           // aluminium kg: outer tube, axle bracket. [typical, confirm]
			1.8,                                           // steel kg: inner tube, cartridge, rod. [typical, confirm]
			58.0 * KMmToM,                                 // outer tube outside diameter. [typical, confirm]
			500.0 * KMmToM,                                // exposed length. [typical, confirm]
			KAnodisedEmissivity,
			1.0,                                           // in the full airflow
		};
	};

	struct FForkLegState
	{
		double OilTempK = KStdTempK + 5.0;                 // 20 C
	};

	/** Where one leg's force came from. */
	struct FForkLegForce
	{
		double SpringN = 0.0;
		double AirN = 0.0;                    // trapped air above the oil
		double CartridgeStaticN = 0.0;        // the compensator's push on the rod
		double TopOutN = 0.0;                 // negative: pulls the leg in near full extension
		double DampingN = 0.0;                // the valves
		double OilLockN = 0.0;
		double FrictionN = 0.0;
		double HardStopN = 0.0;               // metal at either end of travel
		double TotalN = 0.0;
		double AirPressurePa = 0.0;           // absolute
		double DampingPowerW = 0.0;           // heat into the oil (damping, oil lock, friction)
		bool bCavitating = false;
		double GasReleaseMarginPa = 0.0;
		bool bCoilBind = false;
	};

	struct FForkLeg
	{
		FForkLegSpec Spec;
		FCoilSpring Spring;
		FDamper Damper;
		double CompensatorAreaM2 = 0.0;
		double OilLockCupAreaM2 = 0.0;
		double HardStopStiffnessNPerM = 0.0;
		double ThermalCapacityJPerK = 0.0;

		void Derive();
		/** Clicks out from fully in, as the manual counts: compression (base valve needle),
		 *  rebound (needle in the damper rod). Rebuilds the damping tables (~0.1 s). */
		void SetClickers(double CompressionClicksOut, double ReboundClicksOut);

		/** Pure (README rule 8): computes from its arguments and State, changes nothing, so
		 *  RK4 may call it at trial states. SideLoadN: force on the axle across the fork
		 *  (braking, landing), which loads the bushings; 0 if unknown. */
		FForkLegForce Force(const FForkLegState& State, double TravelM, double VelocityMs, double SideLoadN = 0.0) const;
		/** Once per substep: advance the oil temperature by Dt from the heat the force calls
		 *  produced, DissipatedPowerW = the RK4 stage-weighted average of FForkLegForce::
		 *  DampingPowerW (damping + oil lock + friction), cooled by the airflow. */
		void Step(FForkLegState& State, double DissipatedPowerW, double AmbientK, double RoadSpeedMs, double Dt) const;

		/** The cartridge reservoir's pressure (absolute): the leg's air plus the
		 *  compensator spring, which the rod and the oil's swelling push back. */
		double CompensatorPressurePa(double TravelM, double OilTempK, double AirPa) const;
		/** The oil lock alone (also used by the bench). */
		double OilLockForce(double TravelM, double VelocityMs, double OilTempK) const;
	};

	struct FForkSpec
	{
		FForkLegSpec Left;
		FForkLegSpec Right;                   // the KYB SSS has full damping in both legs
	};

	struct FForkState
	{
		FForkLegState Left;
		FForkLegState Right;
	};

	struct FForkForce
	{
		FForkLegForce Left;
		FForkLegForce Right;
		double TotalN = 0.0;
	};

	/** The pair: both legs share the axle, so they see the same travel and speed. */
	struct FFork
	{
		FForkSpec Spec;
		FForkLeg Left;
		FForkLeg Right;
		void Derive();
		void SetClickers(double CompressionClicksOut, double ReboundClicksOut);
		/** Pure; see FForkLeg::Force. */
		FForkForce Force(const FForkState& State, double TravelM, double VelocityMs, double SideLoadN = 0.0) const;
		/** Once per substep, with each leg's stage-averaged DampingPowerW. */
		void Step(FForkState& State, double LeftPowerW, double RightPowerW, double AmbientK, double RoadSpeedMs, double Dt) const;
	};
}
