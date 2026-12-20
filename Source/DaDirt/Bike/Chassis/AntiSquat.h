// AntiSquat.h — what the chain does to the rear suspension under power, and
// what the front brake does to the fork.
//
// Under power the ground pushes the rear tyre forward (traction) and the
// chain's top run pulls the rear sprocket toward the countershaft. Both act
// on the swingarm-and-wheel about the pivot. Weight transfer onto the rear
// (traction x CoG height / wheelbase) tries to squash the shock; traction and
// chain pull, acting below and near the pivot, try to extend it. Anti-squat is
// the ratio: 100 % means they cancel and the rear neither squats nor lifts
// when the throttle opens; above 100 % the rear rises (and the tyre is pushed
// into the ground), below it squats.
//
// Two ways to compute it, which must agree (the antisquat bench checks):
//   - moments about the pivot from first principles (AntiSquatAt.Percent);
//   - Foale's construction (Motorcycle Handling and Chassis Design; datamc):
//     the chain line meets the swingarm line (pivot to axle) at an instant
//     centre; the line from the rear contact patch through it, at angle s,
//     gives AS = tan(s) / (h / wheelbase).
//
// The chain's top run can ride over the swingarm's chain slider near the
// pivot; when it does, the pull on the swingarm acts along the run from the
// slider to the countershaft, not along the free sprocket tangent.

#pragma once

#include "Bike/Chassis/ChassisGeometry.h"

namespace DaBike::Chassis
{
	struct FChainLine
	{
		bool bOnSlider = false;          // the run wraps the chain slider
		FVec2 FrontTangent;              // where the top run leaves the countershaft sprocket (frame)
		FVec2 RearTangent;               // where it touches the rear sprocket, or the slider when wrapped (frame)
		FVec2 Direction;                 // unit, rear -> front: the pull on the swingarm-and-wheel (frame)
		double FreeRunAbovePivotM = 0.0; // the free sprocket-to-sprocket tangent's height above the pivot, square to it
		double FrontRadiusM = 0.0;       // sprocket pitch radii
		double RearRadiusM = 0.0;
	};

	/** The top run at a rear wheel travel, for the given sprockets. Pure. */
	FChainLine ChainTopRun(const FChassis& C, double RearWheelTravelM, int FrontTeeth, int RearTeeth);

	struct FAntiSquat
	{
		double Percent = 0.0;            // moment method
		double PercentGraphical = 0.0;   // Foale's construction
		double SquatLineAngleRad = 0.0;  // contact patch -> instant centre, above the ground
		double ChainAngleRad = 0.0;      // chain pull above the ground (positive: pulls forward and up)
		double ChainArmAbovePivotM = 0.0;// chain pull line's distance above the pivot (positive: above, pro-squat)
		FVec2 InstantCentreGround;       // ground coords
		bool bOnSlider = false;
	};

	/** Anti-squat at a pose for a system CoG height (ground coords). */
	FAntiSquat AntiSquatAt(const FChassis& C, double ForkTravelM, double RearWheelTravelM, double CoGHeightM, int FrontTeeth, int RearTeeth);

	/** Geometric anti-dive of a telescopic fork under front braking: the brake
	 *  force at the contact patch has a component F sin(rake) ALONG the fork,
	 *  pushing the slider in, on top of the weight transfer's F (h/p) cos(rake).
	 *  As a fraction of the weight-transfer part: -tan(rake) p / h. Negative:
	 *  the geometry adds dive; there is no linkage to oppose it. */
	inline double TelescopicAntiDivePercent(double RakeRad, double WheelbaseM, double CoGHeightM)
	{
		return -std::tan(RakeRad) * WheelbaseM / CoGHeightM * 100.0;
	}
}
