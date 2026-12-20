// WheelAssembly.h — one complete wheel: tyre, rim, spokes, hub, bearings,
// axle, brake disc (and on the rear the sprocket), as a mass and inertia
// summed part by part, plus the brake that acts on it.
//
// What the multibody bike reads from here, per wheel:
//   - mass, spin (polar) inertia and diametral inertia, with mud added at a radius;
//   - the gyroscopic moment I_p omega Omega when the spinning wheel is turned;
//   - bearing and seal drag torque;
//   - the tyre (Tyre.h), the structure (SpokedWheel.h) and the brake (Brake.h).
// Rotating parts (everything bolted to the hub) carry the spin inertia; the
// axle and its spacers are clamped in the fork or swingarm and do not spin.
// docs/bike/Wheel.md section 6.

#pragma once

#include "Bike/Common/BikeCommon.h"
#include "Bike/Wheel/Brake.h"
#include "Bike/Wheel/SpokedWheel.h"
#include "Bike/Wheel/Tyre.h"

#include <vector>

namespace DaBike::Wheel
{
	/** A deep-groove ball bearing in the hub. */
	struct FBearingSpec
	{
		const char* Designation = "6004-2RS";
		double BoreM = 20.0e-3;
		double OuterDiameterM = 42.0e-3;
		double WidthM = 12.0e-3;
		double MassKg = 0.069;
		int ContactSeals = 2;
	};

	struct FHubSpec
	{
		/** Hub shell (barrel, flanges, disc and sprocket mounts), kg. [catalogue: KTM OEM rear hub 1,059 g, docs/SoilPhysics.md 6b; Yamaha's 2023 rear hub is "new lightweight", confirm by weighing] */
		double MassKg = 1.06;
		/** Share of the shell mass in the barrel; the rest is the flanges. [typical, confirm] */
		double BarrelMassShare = 0.6;
		double BarrelOuterRadiusM = 0.035;     // [typical, confirm: measure]
		double BarrelLengthM = 0.110;          // [typical, confirm]
		/** Bearings: the rear has three, the front two. [manual: YZ450F 2021 OSM p.119, p.123; designations: typical, confirm on the fiche] */
		int BearingCount = 3;
		FBearingSpec Bearing{ "6005-2RS", 25.0e-3, 47.0e-3, 12.0e-3, 0.080, 2 };
		/** Rolling friction of a deep-groove ball bearing: M = 0.5 mu F d. [catalogue: SKF General Catalogue, "Estimating the frictional moment", mu = 0.0015 for deep groove ball bearings] */
		double BearingFrictionCoefficient = 0.0015;
		/** Drag of one contact seal on a bearing, N m. [typical, confirm: SKF seal model gives a few hundredths of a N m for 20-25 mm RS seals] */
		double BearingSealTorqueNm = 0.04;
		/** The hub's own lip seals against dirt and water, count and drag each, N m. [manual: 2 oil seals per wheel; drag typical, confirm: spin-down test] */
		int HubSealCount = 2;
		double HubSealTorqueNm = 0.10;
		/** Axle (clamped, does not spin) and the collars on it. [typical, confirm: weigh; ADirtWheel uses 0.6 kg for axle and spacers] */
		double AxleMassKg = 0.50;
		double AxleLengthM = 0.300;
		double AxleDiameterM = 25.0e-3;
		double SpacersMassKg = 0.10;
		/** Axial position of the brake disc's friction face from the rim plane, m (+ left). [typical, confirm] */
		double DiscOffsetM = -0.060;
		/** Disc and sprocket bolts, kg, and the radius they sit at. [manual: 6 x M6 disc bolts; masses typical] */
		double FastenersMassKg = 0.10;
		double FastenersRadiusM = 0.050;
	};

	struct FSprocketSpec
	{
		/** Teeth and chain pitch. 520 chain = 5/8 in. [typical, confirm: 2027 gearing pending in Reference250.md] */
		int Teeth = 48;
		double ChainPitchM = 0.625 * KInchToM;
		/** Aluminium rear sprocket, kg. [typical, confirm: weigh] */
		double MassKg = 0.42;
		double InnerRadiusM = 0.055;           // the bolt-on carrier ring [typical, confirm]
		double OffsetM = 0.065;                // left of the rim plane (chain on the left) [typical, confirm]
		double PitchRadiusM() const { return ChainPitchM / (2.0 * std::sin(KPi / Teeth)); }
	};

	struct FWheelSpec
	{
		const char* Name = "rear";
		FSpokedWheelSpec Structure;
		FTyreSpec Tyre;
		FHubSpec Hub;
		FBrakeSpec Brake;
		bool bHasSprocket = true;
		FSprocketSpec Sprocket;
		/** Rim locks hold the tyre bead to the rim. [typical, confirm: one per wheel on the YZ; ~70 g each] */
		int RimLockCount = 1;
		double RimLockMassKg = 0.070;
		/** Rubber rim strip over the nipples. [typical, confirm] */
		double RimStripMassKg = 0.040;
		/** Static load on the wheel, N: sets the tyre patch the ground load is spread over. */
		double StaticLoadN = 0.0;
	};

	/** The reference bike and rider, for the benches and the static loads. */
	struct FBikeReference
	{
		double BikeWetMassKg = 107.0;          // [manual: Y-EU 2027]
		double RiderMassKg = 80.0;             // [assumption, as docs/BikeEngineering.md 1]
		/** Share of bike + rider on the front wheel. [typical, confirm: not published for the YZ (Reference250.md 1);
		 *  docs/SoilPhysics.md 6b assumes 52 % rear with the rider; Honda CRF250R 48.6 / 51.4 bike only] */
		double FrontShare = 0.48;
		/** Centre of mass height of bike + rider, m. [typical, confirm: Chassis] */
		double CogHeightM = 0.65;
		double WheelbaseM = 1.480;             // [manual: Y-EU 2027]
		double TotalMassKg() const { return BikeWetMassKg + RiderMassKg; }
		double FrontStaticN() const { return FrontShare * TotalMassKg() * KGravity; }
		double RearStaticN() const { return (1.0 - FrontShare) * TotalMassKg() * KGravity; }
	};

	FWheelSpec FrontWheelSpec(const FBikeReference& Bike = FBikeReference{});
	FWheelSpec RearWheelSpec(const FBikeReference& Bike = FBikeReference{});

	struct FMassItem
	{
		const char* Name = "";
		double MassKg = 0.0;
		double PolarKgM2 = 0.0;
		double DiametralKgM2 = 0.0;      // about a diameter through the wheel centre
		bool bRotates = true;
	};

	struct FWheelMassProps
	{
		double TotalMassKg = 0.0;
		double RotatingMassKg = 0.0;
		double PolarInertiaKgM2 = 0.0;       // spin inertia (rotating parts)
		double DiametralInertiaKgM2 = 0.0;   // rotating parts about a diameter (gyroscopic and wobble)
		double AssemblyDiametralKgM2 = 0.0;  // everything, axle included
		std::vector<FMassItem> Items;
	};

	struct FWheelDerived
	{
		FWheelSpec Spec;
		FTyreDerived Tyre;
		FSpokedWheelDerived Structure;
		FBrakeDerived Brake;
		FWheelMassProps Mass;
		double StaticDeflectionM = 0.0;
		double WheelHopHz = 0.0;             // tyre spring against the wheel's own mass
		double TyreDampingNsPerM = 0.0;      // loss factor at that frequency
	};

	FWheelDerived DeriveWheel(const FWheelSpec& Spec);

	// --- per step (cheap) ---------------------------------------------------------

	struct FWheelInertia
	{
		double MassKg = 0.0;
		double PolarKgM2 = 0.0;
		double DiametralKgM2 = 0.0;
	};

	/** The wheel with mud on the tyre: a ring of mass m at radius r adds m r^2 to the
	 *  spin inertia and m r^2 / 2 about a diameter. */
	FWheelInertia WheelInertiaWithMud(const FWheelMassProps& Mass, const FTyreMud& Mud);

	/** Gyroscopic moment of a wheel spinning at Spin turned at Precession (rad/s): I_p omega Omega, N m. */
	inline double GyroscopicMomentNm(double PolarKgM2, double SpinRadS, double PrecessionRadS) { return PolarKgM2 * SpinRadS * PrecessionRadS; }

	/** Bearing rolling friction (SKF, constant mu) plus seal drag, N m, opposing spin. */
	double BearingDragTorqueNm(const FHubSpec& Hub, double RadialLoadN);
}
