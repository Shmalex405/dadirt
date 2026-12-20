// DaDirt — the tyre on the dirt, as an interface: the types of the one
// tyre-soil contact the test wheel and the bike share. docs/SoilPhysics.md 6.
//
// Plain C++ on purpose, no Unreal types (like DirtMud.h): the bike's
// engine-free assembly (Source/DaDirt/Bike, README rule 8) declares its ground
// callback against these and never sees the Dirtbox. The implementation is
// DirtContact.h / .cpp, which reads the Dirtbox's height window and soils.
//
// Two calls, split the way an RK4 solver needs them:
//
//   Evaluate(ground, tyre, wheel state, mud) -> FContactOut
//       PURE. Reads the ground, changes nothing; the solver calls it at every
//       stage (four times a substep) with trial states. It returns the force
//       the ground puts on the tyre, the one point it acts at, the torque about
//       the axle, the time derivatives of the tyre's slip states, and the RATES
//       at which this contact is working the dirt (pressing, shearing, shoving,
//       throwing) at that state.
//
//   Commit(box, ground, tyre, end state, stage-averaged out, dt, marks, mud)
//       Once per substep, after the solver has stepped, with the RK4-weighted
//       average of the four stage outputs: the rates times dt go into the
//       wheel's marks, and on the marks' cadence the strokes and parcels go to
//       the Dirtbox. So the dirt receives exactly what the bike felt. Landings
//       fire here, from the peak normal load across a touchdown.
//
// Why the normal and the grip are written as they are. The test wheel's old
// contact killed the velocity into the ground each substep (m (-v_n) / dt) and
// capped traction at whatever stopped the slip within that substep. Those are
// integrator moves, not forces, and RK4 cannot use them. Here:
//   - the normal is the carcass spring (k_t = 2 pi p sqrt(R r_c) + structural,
//     docs/SoilPhysics.md 6b) in series with Bekker's soil, plus the carcass
//     damper: one force for one penetration, smooth in the state;
//   - drive and side grip are Janosi-Hanamoto on the tread's slip STATES (SlipX,
//     SlipY: how far the tread in the patch has been dragged relative to the
//     ground, relaxing over the patch length), not on an instantaneous slip
//     ratio that blows up at zero speed. The caller integrates them with the
//     rest of the state, using dSlip from Evaluate;
//   - the plough (a heap shoved ahead) is a resistance smooth in speed.
//
// Units: SI throughout, double precision, positions in BOX metres (the
// Dirtbox's actor origin), z up.
#pragma once

#include "DirtMud.h"

namespace DirtContact
{
	struct FVec3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/** The tyre, as the contact needs it. The bike's DaBike::Wheel::FTyreDerived fills it field for field. */
	struct FTyreSpec
	{
		double OuterRadiusM = 0.34;
		double CrownRadiusM = 0.057;       // the tread's arc across the section (r_c)
		double TreadHalfWidthM = 0.0525;   // the contact is never wider than twice this
		double SectionWidthM = 0.110;      // what pushes water and dirt ahead of it
		double KnobHeightM = 0.019;
		double KnobWidthM = 0.022;
		double LandRatio = 0.20;
		double PressurePa = 83.0e3;
		double StructuralStiffnessNPerM = 0.0;   // carcass stiffness with no air
		double CarcassDampingNsPerM = 0.0;       // the caller's (the bike: eta k / omega)
		double MaxDeflectionM = 0.07;            // flattening before the rim strikes
		double RimStrikeStiffnessNPerM = 0.0;    // what the ground meets past it (0: rigid)
	};

	/**
	 * The wheel's state at one solver stage. Omega is the spin about AxleDir, by
	 * the right-hand rule; the wheel rolls toward Forward = AxleDir x GroundNormal,
	 * so with the axle pointing to the rider's left, Omega > 0 rolls it forward.
	 * Lean comes from AxleDir: an axle tipped out of the ground plane is a lean,
	 * and the contact walks round the crown toward it (r_c sin(lean) across the
	 * tread, the rolling radius down by r_c (1 - cos lean)).
	 */
	struct FWheelState
	{
		FVec3 CentreM;
		FVec3 VelocityMps;
		FVec3 AxleDir;                // unit
		double OmegaRadS = 0.0;
		double SlipXM = 0.0;          // tread drag along the rolling direction, in the patch (+ = tread ahead of the ground)
		double SlipYM = 0.0;          // tread drag across it (+ = toward AxleDir)
	};

	/** What one Evaluate says. Everything in world (box) axes. */
	struct FContactOut
	{
		bool bInContact = false;

		// --- the force, for the solver ---------------------------------------------------
		FVec3 ForceN;                 // on the tyre, from the ground: normal + drive + side + resistances
		FVec3 ApplyAtM;               // the one point it acts at (on both bodies)
		double AxleTorqueNm = 0.0;    // about AxleDir, from the tread force at the rolling radius
		double DSlipXMps = 0.0;       // d SlipX / dt
		double DSlipYMps = 0.0;       // d SlipY / dt

		// --- the contact, for logs, HUDs and the bike's own models -----------------------
		FVec3 NormalDir;              // the ground's push direction (the radius from contact to axle)
		FVec3 ForwardDir;             // rolling direction in the ground plane
		FVec3 LateralDir;             // across it, toward AxleDir
		double LoadN = 0.0;           // the normal force
		double TyreDeflectionM = 0.0;
		double SinkageM = 0.0;        // into the soil, below the surface the tyre met
		double ContactWidthM = 0.0;
		double ContactLengthM = 0.0;
		double LeanRad = 0.0;
		double SlipRatio = 0.0;       // reported; the grip runs on the slip states
		double SlipAngleRad = 0.0;
		double GripCeilingN = 0.0;    // Mohr-Coulomb: c A + N tan(phi)
		double DriveN = 0.0;          // along ForwardDir
		double SideN = 0.0;           // along LateralDir
		double RollingResistanceN = 0.0;
		double PloughN = 0.0;
		double WaterDragN = 0.0;
		double HydroLiftN = 0.0;
		double Carried = 1.0;         // share of a heap ahead the tyre rides over (1) rather than shoves (0)
		double HeapM = 0.0;
		double PondCm = 0.0;
		double SkinCm = 0.0;
		double Compaction = 0.0;      // what the knobs are in
		double Moisture = 0.0;

		// --- what the contact is doing to the dirt, as RATES at this state ----------------
		// Commit integrates the stage average of these over the substep.
		double RollSpeedMps = 0.0;        // ground the patch moves over: the rut and the pack follow it
		double ShearSpeedMps = 0.0;       // tread slip past the roost threshold, capped: the roost follows it
		double SideSlideMps = 0.0;        // signed, along LateralDir: the outer shoulder and the spray
		double ShoveCm3PerS = 0.0;        // signed: bulk the sliding patch drags sideways
		double PloughM2PerS = 0.0;        // heap swept ahead: width x thickness sunk through x speed
		double LayerSolidCm = 0.0;        // the layer under the patch: the most any scoop there can find
		double BearingCompaction = 0.0;   // what the load is on (the skin by its thickness against the sinkage)
		double BearingMoisture = 0.0;
		double MudGroundSaturation = 0.0; // the ground just ahead of the patch, before this pass packs it
		double MudGroundPorosity = 0.45;
		int SoilId = 0;
	};

	/**
	 * The marks a wheel is making: owned by the caller, one per wheel, advanced
	 * only by Commit. Opaque to the bike apart from the totals at the end.
	 */
	struct FTyreMarks
	{
		double StrokeDistanceM = 0.0;
		double StrokeSlipM = 0.0;
		double StrokeSlipSign = 0.0;
		double StrokeTimeS = 0.0;
		double StrokeLoadNs = 0.0;
		double StrokeLoadTimeS = 0.0;
		double StrokeSideSlipM = 0.0;
		double StrokeShoveCm3 = 0.0;
		double StrokePloughM2 = 0.0;
		FVec3 LastPressM;
		bool bHaveLastPress = false;

		// landings: the peak load across a touchdown, fired once it is over
		bool bWasInContact = false;
		double FallSpeedMps = 0.0;
		double SinceImpactS = 100.0;
		double PeakLoadN = 0.0;

		// mud requests waiting for the next frame's flush
		double MudPickCm3 = 0.0;
		double MudFlingCm3 = 0.0;
		int TyreSlot = -1;

		// totals, for tests
		double OdometerM = 0.0;
		double RoostLitres = 0.0;
		double PloughLitres = 0.0;
		double ShovedLitres = 0.0;
		double MudPickedLitres = 0.0;
		double MudFlungLitres = 0.0;
	};
}
