// SuspensionBenchRef.h — the few whole-bike numbers the suspension benches need to
// judge a fork or shock (masses on each axle, the mean link ratio). The chassis
// owns these for real (docs/bike/Chassis.md); the benches use the published or
// typical values below so they can run on their own.

#pragma once

#include "Bike/Common/BikeCommon.h"

namespace DaBike::Suspension::BenchRef
{
	inline constexpr double KBikeWetMassKg = 107.0;        // [manual] 2027 YZ250F, Y-EU / Y-US
	inline constexpr double KRiderMassKg = 80.0;           // [assumption] BikeEngineering.md 1: rider with gear
	inline constexpr double KFrontShare = 0.46;            // [typical, confirm] static share on the front axle, rider aboard
	inline constexpr double KFrontUnsprungKg = 11.0;       // [typical, confirm] wheel, tyre, brake, fork lowers
	inline constexpr double KRearUnsprungKg = 16.0;        // [typical, confirm] wheel, tyre, brake, part of swingarm and chain
	inline constexpr double KRearWheelTravelM = 0.295;     // [manual, OSM 2027 p.2-6] rear wheel travel

	inline constexpr double KRakeRad = 27.0 * KDegToRad;   // [manual] Reference250 s.1: caster 27.0 deg (Yamaha Japan / USA)

	inline double TotalMassKg() { return KBikeWetMassKg + KRiderMassKg; }
	inline double FrontStaticLoadN() { return KFrontShare * TotalMassKg() * KGravity; }
	inline double RearStaticLoadN() { return (1.0 - KFrontShare) * TotalMassKg() * KGravity; }
	inline double FrontSprungKg() { return KFrontShare * TotalMassKg() - KFrontUnsprungKg; }
	inline double RearSprungKg() { return (1.0 - KFrontShare) * TotalMassKg() - KRearUnsprungKg; }
}
