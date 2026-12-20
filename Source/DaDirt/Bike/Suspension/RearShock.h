// RearShock.h — the rear shock as a unit: coil spring, damper, nitrogen reservoir,
// bump stop, seal drag and heat.
//
// The reference is the KYB shock of the 2027 YZ250F (new piston and base valve
// for 2027, shared with the YZ450F): 50 mm bore, a 16 mm shaft, a remote
// reservoir with a nitrogen bladder at ~10 bar. Inside:
//
//   - the main piston on the shaft: a compression stack (44 mm face) and a
//     rebound stack (40 mm face), with the rebound clicker's needle in the
//     hollow shaft bypassing it both ways;
//   - the reservoir's base valve, which every drop of the shaft's displaced oil
//     must pass: a compression stack, in parallel the high-speed compression
//     adjuster (a spring-held poppet whose preload the 17 mm nut sets) and the
//     low-speed compression clicker's needle, and a check for the oil's return;
//   - the bladder: the shaft's volume squeezes the nitrogen, which pushes the
//     shaft out (the "gas force") and keeps the oil behind the piston from
//     cavitating, which is its real job (Damper.h);
//   - the bump rubber on the shaft for the end of the stroke.
//
// The chassis takes this force as a function of shock stroke and stroke speed
// (it owns the linkage that turns wheel travel into shock stroke).
// Conventions as the fork: stroke 0 at full extension, positive compressing;
// force positive pushing the eyes apart. docs/bike/Suspension.md section 8.

#pragma once

#include "Bike/Common/BikeCommon.h"
#include "Bike/Suspension/Damper.h"
#include "Bike/Suspension/SuspensionSprings.h"
#include "Bike/Suspension/SuspensionThermal.h"

namespace DaBike::Suspension
{
	FValveSpec ReferenceShockPiston();
	FValveSpec ReferenceShockBaseValve();
	FDamperSpec ReferenceShockDamper();

	struct FRearShockSpec
	{
		const char* Name = "KYB shock, 50 mm bore, 16 mm shaft (2027 YZ250F reference)";

		double StrokeM = 137.0 * KMmToM;                   // [typical, confirm] Reference250 s.5: 137 mm metal to metal (Ohlins DMX1221 built to the 2025-26 mounts); 2015 OSM 132 mm
		double EyeToEyeM = 460.5 * KMmToM;                 // [manual, OSM 2027 p.10-4] overall length

		// --- spring ---
		FCoilSpringSpec Spring = {
			54.0e3,                                        // N/m. [manual, OSM 2027 p.10-4] standard; options 52/54/56/58/60 N/mm
			275.0 * KMmToM,                                // free length. [typical, confirm] not printed in OSM 2027; 275 mm in the 2015 OSM
			11.8 * KMmToM,                                 // wire. [typical, confirm] chosen so the full-stroke stress stays inside Shigley's limit
			75.3 * KMmToM,                                 // mean coil diameter. [derived] ID 63.5 mm (HiCalibre fitment listing, YZ250F/450F) + wire
		};
		double SpringPreloadM = 7.0 * KMmToM;              // [manual, OSM 2027 p.2-6, 3-32, 10-4] standard 7.0 mm from free length
		double SpringPreloadMinM = 1.5 * KMmToM;           // [manual, OSM 2027] range 1.5-18.0 mm
		double SpringPreloadMaxM = 18.0 * KMmToM;          // [manual, OSM 2027]
		double PreloadPerTurnM = 1.5 * KMmToM;             // [manual, OSM 2027 p.3-32] one turn of the adjusting ring

		// --- nitrogen reservoir ---
		double GasChargePa = 980.0e3;                      // gauge. [typical, confirm] not printed in OSM 2027; 980 kPa in the 2015 OSM; 142 psi = 979 kPa for 2025-26 (tuning database)
		double GasVolumeM3 = 120.0 * KCcToM3;              // at full extension. [typical, confirm]
		double GasChargeTempK = KStdTempK + 5.0;           // charged at 20 C
		double GasPolytropicIndex = KSuspensionPolytropicIndex;

		// --- damper ---
		FDamperSpec Damper = ReferenceShockDamper();

		// --- bump rubber ---
		FBumperSpec Bumper = {
			42.0 * KMmToM,                                 // OD [typical, confirm]
			17.0 * KMmToM,                                 // ID, on the 16 mm shaft [typical, confirm]
			25.0 * KMmToM,                                 // free length [typical, confirm]
			80.0,                                          // Shore A [typical, confirm]
			125.0 * KMmToM,                                // touches 12 mm before the end of stroke [typical, confirm]
		};

		// --- friction (the shaft seal and the piston band) ---
		FFrictionSpec Friction = {
			30.0,                                          // breakaway N [typical, confirm]
			22.25,                                         // sliding N. [paper] Schickhofer et al. 2023: seal friction of a 50 mm / 18 mm MX shock
			5.0e-3,                                        // Stribeck velocity [typical, confirm]
			0.0,                                           // no bushing side loads: the shock has spherical eyes
		};

		// --- heat ---
		FThermalSpec Thermal = {
			380.0 * KCcToM3,                               // oil, body + reservoir [typical, confirm]
			0.9,                                           // aluminium kg: body, reservoir, top mount [typical, confirm]
			0.7,                                           // steel kg: shaft, piston, eye [typical, confirm]
			60.0 * KMmToM,                                 // body outside diameter [typical, confirm]
			300.0 * KMmToM,                                // body + reservoir exposed length [typical, confirm]
			KAnodisedEmissivity,
			0.3,                                           // behind the side panel and the rear wheel's spray: a third of the airflow [typical, confirm]
		};

		// Clickers: the standard settings and ranges live with their needles and the HSC
		// poppet in ReferenceShockPiston / ReferenceShockBaseValve (OSM 2027 p.2-6, 2-7, 3-32, 3-33).
	};

	struct FRearShockState
	{
		double OilTempK = KStdTempK + 5.0;                 // gas follows the oil around the bladder
	};

	struct FRearShockForce
	{
		double SpringN = 0.0;
		double GasN = 0.0;                    // the reservoir pressure on the shaft
		double DampingN = 0.0;
		double BumperN = 0.0;
		double FrictionN = 0.0;
		double HardStopN = 0.0;               // metal past either end of the stroke
		double TotalN = 0.0;
		double GasPressurePa = 0.0;           // absolute
		double DampingPowerW = 0.0;           // heat into the oil (damping + friction)
		bool bCavitating = false;
		double GasReleaseMarginPa = 0.0;
		bool bCoilBind = false;
	};

	struct FRearShock
	{
		FRearShockSpec Spec;
		FCoilSpring Spring;
		FDamper Damper;
		FBumper Bumper;
		double HardStopStiffnessNPerM = 0.0;
		double ThermalCapacityJPerK = 0.0;

		void Derive();
		/** Clicks / turns out from fully in: rebound, low-speed compression, high-speed
		 *  compression. Rebuilds the damping tables (~0.1 s). */
		void SetClickers(double ReboundClicksOut, double LowSpeedCompressionClicksOut, double HighSpeedCompressionTurnsOut);

		/** Absolute nitrogen pressure at a stroke and temperature. */
		double GasPressurePa(double StrokeM, double TempK) const;

		/** Pure (README rule 8): computes from its arguments and State, changes nothing.
		 *  StrokeM, StrokeSpeedMs at the shock (the chassis maps wheel travel to these). */
		FRearShockForce Force(const FRearShockState& State, double StrokeM, double StrokeSpeedMs) const;
		/** Once per substep, with the RK4 stage-averaged FRearShockForce::DampingPowerW. */
		void Step(FRearShockState& State, double DissipatedPowerW, double AmbientK, double RoadSpeedMs, double Dt) const;
	};
}
