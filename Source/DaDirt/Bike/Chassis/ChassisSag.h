// ChassisSag.h — static sag as an equilibrium of the whole bike.
//
// Sag is how far the suspension sinks under the bike's own weight (static or
// "free" sag) and with the rider aboard (race sag). It is the mechanic's first
// measurement because it checks three things at once: the spring, the
// linkage and the masses. Here it is solved, not set:
//
//   1. the whole bike (plus rider) on flat ground splits its weight between the
//      tyres by where the CoG sits between the contact patches;
//   2. the front: the fork springs carry the front load's component along the
//      fork, less the unsprung parts' weight (virtual work along the fork);
//   3. the rear: the shock force, through the linkage, balances the rear load
//      less the unsprung parts' weight (virtual work in wheel travel: the shock
//      force divides by the leverage ratio);
//   and the pose changes the split, so the three are iterated to agreement.
//
// The fork and shock belong to the Suspension area: their force arrives as a
// function of their own travel, positive pushing the ends apart. Pure function.

#pragma once

#include "Bike/Chassis/ChassisMass.h"

#include <functional>
#include <vector>

namespace DaBike::Chassis
{
	/** Force (N, positive extending) as a function of the unit's own travel (m, positive compressing). */
	using FForceOfTravel = std::function<double(double TravelM)>;

	struct FSagResult
	{
		bool bConverged = false;
		int Iterations = 0;
		double ForkTravelM = 0.0;      // along the fork
		double RearWheelTravelM = 0.0; // axle rise: this IS the sag a mechanic reads
		double ShockStrokeM = 0.0;
		double LeverageRatio = 0.0;
		double FrontLoadN = 0.0;       // ground reactions
		double RearLoadN = 0.0;
		double ForkForceN = 0.0;
		double ShockForceN = 0.0;
		double TotalMassKg = 0.0;
		FVec2 CoGGround;               // whole system, ground coords (x from below the pivot)
		FGroundPose Pose;
	};

	/** Static equilibrium on flat ground. Rider may be null (static sag). */
	FSagResult SolveSag(const FChassis& C, const std::vector<FMassItem>& Parts, const FRiderPose* Rider,
		const FForceOfTravel& ShockForceOfStroke, const FForceOfTravel& ForkForceOfTravel);
}
