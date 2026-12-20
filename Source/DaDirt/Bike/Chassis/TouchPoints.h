// TouchPoints.h — where the rider touches the bike: pegs, grips, bars, seat,
// the shrouds at the knees. Frame coordinates (ChassisFrame.h: origin the
// swingarm pivot, x forward, y left, z up, metres, axes level with the ground
// when the bike stands topped out). Left-side points are given; the right
// side is the mirror (y -> -y). No dependency beyond the frame types.
//
// Source of the x and z values: the 2027 YZ250F launch photo "yz.jpg" (Cycle
// News gallery; right side, on a stand, so fully extended), scaled at 2.474
// mm/px from the 1480 mm wheelbase and levelled so both tyres touch flat
// ground. Widths: the 825 mm overall width [manual] and the launch photo
// "yztop.jpg" (from above and behind). docs/bike/Chassis.md §9.
//
// The bar clamp, the bars and the grips are fixed to the top triple clamp and
// turn with the steering: these are their straight-ahead positions; rotate
// them about the steering axis with SteerPoint (ChassisGeometry.h).

#pragma once

#include "Bike/Chassis/ChassisFrame.h"

#include <array>

namespace DaBike::Chassis
{
	struct FTouchPointsSpec
	{
		// --- Footpegs (left; right mirrored) ---
		// Centre of the peg's top plate. x, z [measured, photo +-5 mm]: the peg sits
		// directly under the swingarm pivot, 71 mm below it. y [typical, confirm]:
		// mount 100 mm off the centre plane plus half the peg; the top photo gives
		// 310-380 mm tip to tip, i.e. 0.12-0.15 m to the centre.
		FVec3 FootpegCentre{ 0.0 * KMmToM, 143.0 * KMmToM, -71.3 * KMmToM };
		double PegWidthM = 57.0 * KMmToM;            // fore-aft, the cleated plate [typical, confirm] (MX "wide" pegs 55-60 mm)
		double PegLengthM = 85.0 * KMmToM;           // outward from the mount [typical, confirm]

		// --- Handlebar and grips (left grip; right mirrored) ---
		double BarWidthM = 825.0 * KMmToM;           // [manual] overall width 825 mm, set by the bar ends
		double GripLengthM = 130.0 * KMmToM;         // [typical, confirm] MX half-waffle grip
		double GripDiameterM = 32.0 * KMmToM;        // [typical, confirm] over a 7/8 in (22.2 mm) bar end
		// Grip centre: x, z [measured, photo +-8 mm]; y = half the bar width minus half a grip
		FVec3 GripCentre{ 401.8 * KMmToM, 0.5 * 825.0 * KMmToM - 0.5 * 130.0 * KMmToM, 769.3 * KMmToM };
		// Centre of the bar clamp on the top triple clamp, on the centre plane [measured, photo +-8 mm]
		FVec3 BarClampCentre{ 441.1 * KMmToM, 0.0, 696.1 * KMmToM };
		// Bend, as the side view shows it: grip centre above and behind the clamp [derived from the two points above]
		double BarRiseM = (769.3 - 696.1) * KMmToM;  // 73 mm
		double BarSweepM = (441.1 - 401.8) * KMmToM; // 39 mm back

		// --- Seat: top surface along the centre line, rear to front ---
		// [measured, photo +-5 mm]; the last point is where the seat rises onto the tank cover.
		std::array<FVec2, 4> SeatLine{ {
			FVec2(-436.6 * KMmToM, 486.8 * KMmToM),
			FVec2(-127.3 * KMmToM, 489.4 * KMmToM),
			FVec2(120.2 * KMmToM, 490.2 * KMmToM),
			FVec2(292.1 * KMmToM, 538.4 * KMmToM) } };
		double SeatWidthM = 220.0 * KMmToM;          // [typical, confirm] where the rider sits
		double SeatHeightMeasureX = -127.3 * KMmToM; // where the 970 mm seat height is read: the middle of the flat [typical, confirm]

		// --- Knees on the shrouds / tank cover ---
		// Width across the bodywork where the knees grip, and the widest point of
		// the radiator shrouds [measured, top photo "yztop.jpg" +-10 %].
		double KneeWidthM = 290.0 * KMmToM;
		double ShroudMaxWidthM = 350.0 * KMmToM;
		// Knee contact centre (left), where the shroud meets the tank cover [measured, photo +-20 mm in x, z]
		FVec3 KneeContact{ 300.0 * KMmToM, 145.0 * KMmToM, 500.0 * KMmToM };
	};

	/** Seat-top height (frame z) at frame x, by straight lines between the seat points (held flat beyond the ends). */
	inline double SeatTopZAt(const FTouchPointsSpec& T, double X)
	{
		const auto& P = T.SeatLine;
		if (X <= P[0].X)
		{
			return P[0].Z;
		}
		for (size_t I = 1; I < P.size(); ++I)
		{
			if (X <= P[I].X)
			{
				const double U = (X - P[I - 1].X) / (P[I].X - P[I - 1].X);
				return P[I - 1].Z + U * (P[I].Z - P[I - 1].Z);
			}
		}
		return P[P.size() - 1].Z;
	}
}
