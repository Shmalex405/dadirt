// ChassisBenchRef.h — the published numbers the chassis benches check
// against, and the stand-in springs they feed the chassis with.
//
// The fork and shock as units belong to the Suspension area; the chassis only
// takes their force as a function of stroke. The benches feed it a plain coil
// spring at the manual's rate and preload, which is what a suspension tuner's
// sag sheet assumes too. Bench-only: the multibody wires in the real units.

#pragma once

#include "Bike/Common/BikeCommon.h"

#include <algorithm>

namespace DaBike::Chassis::BenchRef
{
	inline constexpr double KNPerMmToNPerM = 1.0e3;

	// --- Rear shock spring (Reference250 §5) ---
	inline constexpr double ShockSpringRateNPerM = 54.0 * KNPerMmToNPerM;  // [manual, OSM 2027 p. 10-4] (options 52-60)
	inline constexpr double ShockSpringFreeLengthM = 275.0 * KMmToM;       // [typical, confirm] OSM15 (not printed in OSM27)
	inline constexpr double ShockPreloadStockM = 7.0 * KMmToM;             // [manual, OSM 2027 p. 2-6, 10-4] turned in from free length: 378 N
	inline constexpr double ShockPreloadMinM = 1.5 * KMmToM;               // [manual, OSM 2027 p. 3-32]
	inline constexpr double ShockPreloadMaxM = 18.0 * KMmToM;              // [manual, OSM 2027 p. 3-32]
	inline constexpr double ShockPreloadPerTurnM = 1.5 * KMmToM;           // [manual, OSM 2027 p. 3-32] one turn of the adjusting ring

	// --- Fork springs (Reference250 §4) ---
	inline constexpr double ForkSpringRatePerLegNPerM = 4.7 * KNPerMmToNPerM;  // [manual, OSM 2027 p. 10-3]
	inline constexpr int ForkLegs = 2;
	inline constexpr double ForkPreloadM = 5.0 * KMmToM;                   // [typical, confirm] KYB SSS spring preload; not published
	inline constexpr double ForkTravelM = 310.0 * KMmToM;                  // [manual]

	// --- Published sag (Reference250 §5) ---
	inline constexpr double RaceSagYamahaLoM = 90.0 * KMmToM;              // [manual, OSM 2027 p. 10-3] "sunken length" 90-100 mm, rider aboard,
	inline constexpr double RaceSagYamahaHiM = 100.0 * KMmToM;             //   measured from the bike on a stand (topped out)
	inline constexpr double RaceSagTestersLoM = 102.0 * KMmToM;            // [measured] testers' 2027 baselines: KF 103, CN-R 105 (not stock)
	inline constexpr double RaceSagTestersHiM = 106.0 * KMmToM;            // [catalogue] JBI 101-106 mm for its 2025-26 setups
	inline constexpr double StaticSagLoM = 25.0 * KMmToM;                  // [typical, confirm] tuners' rule: with race sag set, free (static) sag of
	inline constexpr double StaticSagHiM = 40.0 * KMmToM;                  //   25-40 mm says the spring suits the rider. KTM 2026 manual: 35 static / 105 rider [manual, KTM]

	/** Linear coil spring force (N, positive pushing the ends apart) at a
	 *  compression StrokeM beyond its preload. Never negative: a spring that
	 *  is not touching its seats pushes nothing. */
	inline double CoilForceN(double RateNPerM, double PreloadM, double StrokeM)
	{
		return std::max(0.0, RateNPerM * (PreloadM + StrokeM));
	}
}
