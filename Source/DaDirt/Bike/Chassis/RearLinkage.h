// RearLinkage.h — the swingarm and the rising-rate linkage, solved exactly.
//
// Yamaha's layout (the 2015 OSM torque table names the joints: "relay arm
// bolt (swingarm side)", "connecting arm bolt (relay arm side)", "connecting
// arm bolt (frame side)"):
//
//   swingarm  — pivots on the frame at the origin; carries the rear axle and,
//               on a lug under its front, the relay arm pivot R.
//   relay arm — a triangle (Yamaha's name; tuners say rocker or knuckle) with
//               three bearings: R on the swingarm, the connecting-rod pin A,
//               and the shock's lower eye S.
//   connecting rod — the "dog bone" (Yamaha: connecting arm), A to the frame
//               mount F. 142.0 mm centre to centre [catalogue].
//   shock     — from its top mount T on the frame to S.
//
// As the wheel rises the swingarm carries R up, the rod holds A back toward
// the frame, so the relay arm turns and drives S up faster and faster: the
// shock is squeezed more per millimetre of wheel travel deep in the stroke.
// That is the rising rate. The leverage ratio LR = d(wheel travel)/d(shock
// stroke) falls through the travel, so the wheel rate k_shock / LR^2 rises.
//
// Every position below is the frame point AT FULL EXTENSION (topped out); the
// solver moves them. Positions come from a scaled side photo (see the spec
// comments and docs/bike/Chassis.md §4); the shock top mount, hidden behind
// the side panel, is solved from the shock length and stroke. The position
// solution is the exact closed loop (two-circle intersection), and the ratio
// comes from the exact velocity analysis, not a fitted curve.

#pragma once

#include "Bike/Chassis/ChassisFrame.h"

namespace DaBike::Chassis
{
	/** The swingarm as built. */
	struct FSwingarmSpec
	{
		// Rear axle centre at full extension, frame coords. Measured on a scaled
		// side photo of the 2027 YZ250F on a stand (Cycle News launch gallery,
		// image "yz.jpg", 2.474 mm/px from the 1480 mm wheelbase) [measured, photo
		// +-5 mm]. Gives a 585.3 mm swingarm; Honda CRF250R publishes 585.2 mm
		// (Reference250 §1 cross-check). The axle sits wherever the chain adjusters
		// put it; this is the position in that photo.
		FVec2 RearAxleAtFullExtension{ -556.8 * KMmToM, -180.5 * KMmToM };

		// Rear wheel travel at full shock stroke: 295 mm [manual, OSM 2027 p. 2-6].
		// (Yamaha USA's 12.3 in = 312 mm is wrong for 2027; it was the 2025-26 figure.)
		double RearWheelTravelM = 295.0 * KMmToM;

		// For drawing the part (BikeEngineering B6) [typical, confirm]
		double ArmDepthAtPivotM = 80.0 * KMmToM;     // measured on the photo, +-10 mm
		double ArmDepthAtAxleM = 45.0 * KMmToM;      // measured on the photo, +-10 mm
		double ArmWidthAtPivotM = 230.0 * KMmToM;    // outside width across the pivot bosses [typical, confirm]
	};

	/** The linkage as built: points at full extension, frame coords. */
	struct FRearLinkageSpec
	{
		// Photo yz.jpg (see FSwingarmSpec), relative to the pivot shaft head,
		// levelled so both tyres touch flat ground [measured, photo +-4 mm each].
		FVec2 RelayPivotOnSwingarm{ -164.9 * KMmToM, -103.2 * KMmToM };   // R: boss just under the swingarm
		FVec2 RodPinOnRelay{ -168.6 * KMmToM, -145.4 * KMmToM };          // A: rear eye of the H-section rod
		FVec2 ShockEyeOnRelay{ -111.3 * KMmToM, -158.6 * KMmToM };        // S: lowest bolt of the relay arm
		FVec2 RodFrameMount{ -36.5 * KMmToM, -92.1 * KMmToM };            // F: frame boss the rod's front eye bolts to

		// Connecting rod centre-to-centre: 142.0 mm [catalogue] (Luxon MX:
		// "stock Yamaha 250F and 450F length is 142 mm", parts unchanged 2024-27).
		// The photo measures 142.4 mm, which also confirms the photo scale. At
		// build the rod pin A is slid along the measured rod line to the
		// catalogue length (a 0.4 mm move).
		double RodLengthM = 142.0 * KMmToM;

		// Shock (the Suspension area owns the unit; these are its two lengths
		// that the linkage needs). Eye to eye 460.5 mm [manual, OSM 2027 p. 10-4].
		// Stroke not printed: 137 mm metal to metal on the Ohlins TTX built for these
		// mounts [typical, confirm] (Reference250 §5). The sag bench finds 132 mm
		// (the 2015 KYB's stroke) fits Yamaha's sag window better; see Chassis.md §5.
		double ShockLengthExtendedM = 460.5 * KMmToM;
		double ShockStrokeM = 137.0 * KMmToM;

		// The shock top mount is hidden by the side panel in every photo. With
		// bSolveShockTopMount it is solved exactly: the one point that is
		// ShockLengthExtendedM from S at full extension AND ShockLengthExtendedM -
		// ShockStrokeM from S at full wheel travel (two circles). Set it false
		// and fill ShockTopMount once the real mount is measured; the wheel travel
		// then becomes an output.
		bool bSolveShockTopMount = true;
		FVec2 ShockTopMount{ -61.0 * KMmToM, 299.0 * KMmToM };            // used only when !bSolveShockTopMount

		// Masses for the multibody and the sag's virtual work
		double RelayArmMassKg = 0.55;                // forged aluminium relay arm with bearings [typical, confirm]
		double RodMassKg = 0.466;                    // [catalogue] Luxon: stock link 466 g
	};

	/** Built once from the specs: everything the solver needs. */
	struct FRearLinkage
	{
		FSwingarmSpec Arm;
		FRearLinkageSpec Spec;

		double SwingarmLengthM = 0.0;     // pivot to rear axle
		FVec2 R0, A0, S0, F, T;           // R, A, S at full extension; F and T frame-fixed
		double RelayRA = 0.0;             // |A - R|
		double RelayRS = 0.0;             // |S - R|
		double RelayAngleAS = 0.0;        // plot angle of (S - R) minus plot angle of (A - R), fixed by the part
		bool bRodBranchLeft = true;       // which circle-intersection branch A lives on
		double ShockLengthExtendedM = 0.0;
		bool bShockTopSolved = false;     // the two-circle solve succeeded (or a mount was given)
		double MaxRotationRad = 0.0;      // swingarm rotation where the shock bottoms
	};

	/** The linkage at one swingarm position, with its first-order kinematics. */
	struct FRearState
	{
		bool bValid = false;              // false past toggle (the rod cannot reach)
		double SwingarmRotationRad = 0.0; // about +y from full extension; positive lifts the axle
		double WheelTravelM = 0.0;        // axle rise along frame z
		FVec2 RearAxle;
		FVec2 RelayPivot;                 // R
		FVec2 RodPin;                     // A
		FVec2 ShockEye;                   // S
		double ShockLengthM = 0.0;        // eye to eye
		double ShockStrokeM = 0.0;        // extended length minus length
		double WheelRatePerRad = 0.0;     // dW/dpsi, m/rad
		double StrokeRatePerRad = 0.0;    // ds/dpsi, m/rad
		double RelayOmegaPerSwing = 0.0;  // relay arm angular rate per unit swingarm rate (+y sense)
		double RodOmegaPerSwing = 0.0;    // rod angular rate per unit swingarm rate
		double LeverageRatio = 0.0;       // dW/ds: wheel motion per shock motion
		double TransmissionAngleRad = 0.0;// angle at A between the rod and A->R; 90 deg is ideal, 0 or 180 is toggle
	};

	FRearLinkage BuildRearLinkage(const FSwingarmSpec& Arm, const FRearLinkageSpec& Spec);

	/** Wheel travel for a swingarm rotation, and back (the axle moves on a circle). */
	double WheelTravelAtRotation(const FRearLinkage& L, double RotationRad);
	double RotationAtWheelTravel(const FRearLinkage& L, double WheelTravelM);

	/** Exact position and velocity solution at a swingarm rotation. */
	FRearState SolveRearAtRotation(const FRearLinkage& L, double RotationRad);
	FRearState SolveRearAtWheelTravel(const FRearLinkage& L, double WheelTravelM);
	/** Inverse: the wheel travel at which the shock has moved StrokeM (bisection; stroke rises monotonically). */
	FRearState SolveRearAtShockStroke(const FRearLinkage& L, double StrokeM);

	/** Spring rate seen at the wheel: k_shock / LR^2 (N/m). Exact for a
	 *  linear spring when the ratio's own slope is ignored; WheelForceN below is
	 *  the exact force. */
	inline double WheelRateNPerM(const FRearState& S, double ShockRateNPerM)
	{
		return S.LeverageRatio > 0.0 ? ShockRateNPerM / (S.LeverageRatio * S.LeverageRatio) : 0.0;
	}
	/** Vertical force at the axle that balances a shock force (virtual work): F_shock / LR. */
	inline double WheelForceN(const FRearState& S, double ShockForceN)
	{
		return S.LeverageRatio > 0.0 ? ShockForceN / S.LeverageRatio : 0.0;
	}

	/** Race Tech's "% rise in rate" for dirt bikes: (LR@50 - LR@250)/LR@50 x 100,
	 *  wheel travel in mm (DMS/Race Tech ShockClock Help 8.5.1). */
	double RaceTechRiseInRatePercent(const FRearLinkage& L);
}
