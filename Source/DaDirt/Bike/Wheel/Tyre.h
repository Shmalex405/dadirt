// Tyre.h — the tyre as a structure: size, the round crown, the knobs, the
// carcass spring and damper, and where its mass sits.
//
// What it is NOT: the tyre-soil contact. Sinkage, traction, ruts, roost and
// the climb-or-shove rule live in the dirt code (Source/DaDirt/Dirt/DirtWheel,
// docs/SoilPhysics.md 6). This file gives that code, and the bike, the tyre's
// shape and its spring: the numbers the contact is computed with.
//
// "The angles of the roundness" (BikeEngineering.md 3.1). An MX tyre's tread
// is close to a circular arc across the section, the crown, of radius r_c.
// The tyre is then a torus: a circle of radius r_c swept round a circle of
// radius R - r_c. Lean the wheel by phi and the contact moves r_c sin(phi)
// across the tread toward the lean, the contact point's distance from the
// axle (the rolling radius) drops by r_c (1 - cos phi), and the axle sits at
// (R - r_c) cos(phi) + r_c above flat ground. docs/bike/Wheel.md section 5.
//
// The carcass spring is the membrane model docs/SoilPhysics.md 6b derived and
// ADirtWheel::TyreStiffnessNPerM runs: at pressure p the carcass carries its
// load over a patch of area N / p; for a round tyre that patch is an ellipse
// 2 sqrt(2 R d) long and 2 sqrt(2 r_c d) wide, so d = N / (2 pi p sqrt(R r_c))
// and k = 2 pi p sqrt(R r_c), linear in the deflection d.

#pragma once

#include "Bike/Common/BikeCommon.h"

namespace DaBike::Wheel
{
	/** The tyre as built. Defaults: the reference REAR, a 110/90-19 62M Dunlop
	 *  Geomax MX33 on the 2027 YZ250F. FrontTyreSpec() gives the 80/100-21 51M MX33F. */
	struct FTyreSpec
	{
		// --- size ------------------------------------------------------------------
		/** Size code 110/90-19 62M: nominal section width, aspect ratio, rim diameter. [manual, OSM 2027 p. 2-5] */
		double NominalSectionWidthM = 0.110;
		double AspectRatio = 0.90;
		/** Bead seat diameter, m (ETRTO code 19). [catalogue: ETRTO] */
		double BeadSeatDiameterM = 19.0 * KInchToM;
		/** Outside diameter, m: the size code's 482.6 + 2 x 0.90 x 110 = 680.6 mm, as docs/SoilPhysics.md 6b and
		 *  ADirtWheel use. [manual: size code; Reference250.md 6 "use SP6b"; replace with a tape measurement] */
		double OuterDiameterM = 19.0 * KInchToM + 2.0 * 0.90 * 0.110;
		/** What Dunlop lists for the MX33's successor, the MX34 110/90-19 62M: 27.56 in outside, 4.92 in wide over
		 *  the shoulder knobs (Dunlop no longer lists the MX33 in this size). Shown beside the model, not used. [catalogue] */
		double MakerListedOuterDiameterM = 27.56 * KInchToM;
		double MakerListedWidthM = 4.92 * KInchToM;

		// --- the crown ("the roundness") --------------------------------------------
		/** Half the width across the tread blocks, m. [docs/SoilPhysics.md 6b, as ADirtWheel; confirm by measuring] */
		double TreadHalfWidthM = 0.0525;
		/** Drop from the crown centre to the tread edge, m. [catalogue: Sumitomo off-road tyre patent US 7,874,330, "from 30 to 40 mm"; ADirtWheel uses 35] */
		double CrownDropM = 0.035;

		// --- tread ------------------------------------------------------------------
		/** Block (knob) height, m. [docs/SoilPhysics.md 6b: patents US 7,874,330 "7 to 19 mm", soft-terrain rears at the top;
		 *  Dunlop lists the MX34 110/90-19's full tread depth as 23/32 in = 18.3 mm] */
		double KnobHeightM = 0.019;
		double MakerListedTreadDepthM = (23.0 / 32.0) * KInchToM;
		/** Share of the tread that is block top. [catalogue: patents US 7,874,330 / EP 3,047,981 "preferably 10-30 %"; ADirtWheel 0.20] */
		double LandRatio = 0.20;
		/** A block's side, m: how much knob wall mud in a void grips (DirtMud::FTread::KnobWidthM). [typical, confirm: measure an MX33 centre block; DirtMud's default 22 mm] */
		double KnobWidthM = 0.022;
		/** Rubber under the knobs, over the carcass, m. [typical, confirm: section a worn-out tyre, 3-5 mm] */
		double UndertreadM = 4.0e-3;
		/** Carcass (two bias plies and their rubber), m. [typical, confirm: 3-4 mm] */
		double CarcassThicknessM = 3.0e-3;
		/** Tread rubber density. [typical: carbon-black filled NR/SBR compounds 1,100-1,200 kg/m3] */
		double RubberDensityKgPerM3 = 1150.0;

		// --- inflation and the carcass spring ----------------------------------------
		/** Cold pressure, Pa: the standard 100 kPa (15 psi) front and rear. [manual, OSM 2027 p. 2-5] Yamaha's tuning
		 *  range: 60-80 kPa for rain, mud, sand or slippery ground, 100-120 kPa for stony or hard ground [manual, OSM 2027 p. 10-1]. */
		double PressurePa = 100.0e3;
		/** What the dirt tests and ADirtWheel run: 12 psi rear, 13 front, the racers' ballpark at the soft end of Yamaha's
		 *  range (Motocross Action; docs/SoilPhysics.md 6b). Bench rows only. */
		double DirtTestPressurePa = 83.0e3;
		/** Stiffness the carcass keeps with no air in it, N/m. Not published for any MX tyre; 0 until a drop test measures it. [typical, confirm] */
		double StructuralStiffnessNPerM = 0.0;
		/** Hysteresis loss factor of the carcass in vertical cycling (energy lost per cycle / (2 pi x peak stored)). [typical, confirm: tan delta of tyre compounds 0.1-0.3, carcass cords lower; drop-test rebound will measure it] */
		double LossFactor = 0.10;

		// --- mass ---------------------------------------------------------------------
		/** Tyre mass, kg. [catalogue: Dunlop MX33 110/90-19 listed at 5.5 kg, docs/SoilPhysics.md 6b] */
		double MassKg = 5.5;
		/** Inner tube, kg. [typical, confirm: standard 19 in MX tube 0.9-1.0 kg, heavy duty 1.3-1.5] */
		double TubeMassKg = 1.0;
		/** Tube wall, m (two layers sit between rim and ground when the rim strikes). [typical, confirm: 1.5 mm standard, 3 mm heavy duty] */
		double TubeWallM = 1.5e-3;
	};

	FTyreSpec RearTyreSpec();
	FTyreSpec FrontTyreSpec();

	/** The tread as the mud model (Source/DaDirt/Dirt/DirtMud.h, DirtMud::FTread)
	 *  takes it: same names, plain numbers. The contact side (ContactWidthM,
	 *  SinkageM) comes from the dirt. */
	struct FTyreTread
	{
		double RadiusM = 0.0;             // outside radius, over the knobs
		double TreadWidthM = 0.0;         // across the blocks
		double KnobHeightM = 0.0;
		double LandRatio = 0.0;
		double KnobWidthM = 0.0;
	};

	/** What the mud model hands back each step (DirtMud::FMudOnTyre): the wheel owns it. */
	struct FTyreMud
	{
		double MassKg = 0.0;               // grains and their pore water on the tyre
		double RadiusM = 0.0;              // the mud centroid's radius from the axle
		double EffectiveKnobHeightM = -1.0; // how far the knobs stand proud of the mud; < 0 = no mud model running (clean)
	};

	struct FTyreDerived
	{
		FTyreSpec Spec;
		double OuterRadiusM = 0.0;
		double SizeCodeOuterDiameterM = 0.0;  // bead seat + 2 x width x aspect: the carcass size the code names
		double CrownRadiusM = 0.0;            // r_c, from tread half-width and crown drop
		double TreadEdgeAngleRad = 0.0;       // lean at which the contact reaches the tread edge
		double SectionHeightM = 0.0;          // outer radius - bead seat radius
		double MaxDeflectionM = 0.0;          // flattening before the rim flange strikes through the tyre
		double StiffnessNPerM = 0.0;          // upright, at the spec pressure
		// mass split (from the tread geometry; the carcass takes the rest)
		double KnobMassKg = 0.0;
		double UndertreadMassKg = 0.0;
		double CarcassMassKg = 0.0;
		double PolarInertiaKgM2 = 0.0;        // tyre + tube about the axle
		double DiametralInertiaKgM2 = 0.0;    // tyre + tube about a diameter
		double TubePolarInertiaKgM2 = 0.0;
		double TubeDiametralInertiaKgM2 = 0.0;
		/** Set by the wheel assembly: the structure's radial stiffness, which is what
		 *  the ground meets once the rim strikes through the tyre. */
		double RimStrikeStiffnessNPerM = 0.0;
	};

	/** Rim flange height and inner width come from the rim the tyre is mounted on (FRimSpec). */
	FTyreDerived DeriveTyre(const FTyreSpec& Spec, double RimFlangeHeightM, double RimInnerWidthM);

	// --- per-step geometry and spring (cheap, no allocation) ----------------------

	/** Distance from the axle to the contact point at lean Phi (rad): R - r_c (1 - cos phi), held at the tread edge beyond it. */
	double RollingRadiusAtLeanM(const FTyreDerived& T, double LeanRad);
	/** How far across the tread the contact sits at lean Phi, m, positive toward the lean: r_c sin(phi). */
	double ContactOffsetAtLeanM(const FTyreDerived& T, double LeanRad);
	/** Height of the axle above flat ground at lean Phi with no load, m: (R - r_c) cos(phi) + r_c. */
	double AxleHeightAtLeanM(const FTyreDerived& T, double LeanRad);

	/** Membrane carcass stiffness at pressure P and lean Phi, N/m: 2 pi p sqrt(rho(phi) r_c) + structural. */
	double CarcassStiffnessNPerM(const FTyreDerived& T, double PressurePa, double LeanRad);
	/** Equivalent viscous damping at angular frequency Omega (rad/s): c = eta k / omega. */
	double CarcassDampingNsPerM(const FTyreDerived& T, double PressurePa, double OmegaRadS);

	struct FTyreRadialForce
	{
		double SpringN = 0.0;
		double DampingN = 0.0;
		double RimStrikeN = 0.0;     // rim flange through the tyre: the wheel structure takes it
		double TotalN = 0.0;         // >= 0: a tyre pushes, never pulls
		bool bRimStrike = false;
	};

	/** Normal force of the carcass for a deflection (m, positive = flattened)
	 *  and its rate (m/s, positive = flattening). Pure (README rule 8): safe at
	 *  RK4's trial states. */
	FTyreRadialForce CarcassForce(const FTyreDerived& T, double PressurePa, double LeanRad, double DeflectionM, double DeflectionRateMs, double DampingNsPerM);

	/** Static deflection, patch and radii under a load (upright or leaned). */
	struct FTyreLoaded
	{
		double DeflectionM = 0.0;
		double ContactLengthM = 0.0;
		double ContactWidthM = 0.0;
		double LoadedRadiusM = 0.0;          // axle to ground
		double EffectiveRollingRadiusM = 0.0; // v / omega when rolling free (R - d/3, Pacejka)
		double PatchHalfAngleRad = 0.0;      // the arc the bead spreads the load over
	};
	FTyreLoaded TyreUnderLoad(const FTyreDerived& T, double PressurePa, double LeanRad, double LoadN);

	/** The tread numbers for the mud model. */
	FTyreTread TreadForMud(const FTyreDerived& T);
	/** Knob height the dirt should use with mud in the tread. */
	double EffectiveKnobHeightM(const FTyreDerived& T, const FTyreMud& Mud);
}
