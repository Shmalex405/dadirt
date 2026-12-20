// RiderBikeInterface.h — everything the rider and the bike say to each other.
//
// The rider touches the bike in four places and nowhere else: boot soles on
// the footpegs, hands on the grips, seat of the pants on the seat, knees on
// the shrouds. Each is a compliant contact with friction (RiderContacts.h),
// and every force it makes is applied at ONE world point to both bodies, so
// bike + rider momentum is exact. The rider also works the controls with real
// forces and angles: lever force on the front brake, boot force on the rear
// pedal, throttle twist, clutch lever force, shift events.
//
// Frames (agreed with the bike session, docs/bike/README.md):
// - Frame body: right-handed, x forward, y left, z up, metres; origin on the
//   swingarm pivot axis on the centre plane; axes level when the bike stands on
//   both wheels with the suspension fully extended.
// - Steering body: origin on the steering axis at the top triple clamp; z up
//   the steering axis; x forward, perpendicular to it, at zero steer. The grips
//   belong to this body.
//
// Until the Chassis area publishes its touch points (FTouchPointsSpec), the
// defaults below are placeholders for the 2027 YZ250F, each tagged; at
// integration the chassis numbers are copied in field by field.

#pragma once

#include "Bike/Rider/RiderMath.h"

namespace DaBike::Rider
{
	/**
	 * Where the rider can touch the bike. Left-side values; the right side mirrors y.
	 * Defaults: the 2027 YZ250F as the Chassis area measured it (Chassis/TouchPoints.h,
	 * launch side photo scaled by the 1480 mm wheelbase; docs/bike/Chassis.md 9) and
	 * the steering axis BuildChassis derives. At integration FTouchPointsSpec is
	 * copied in field by field.
	 */
	struct FBikeTouchSpec
	{
		// ---- Frame body ----
		/** Footpeg top-plate centre, left peg: directly under the pivot, 71 mm below [measured, photo];
		 *  143 mm off centre [typical, confirm]. */
		FVec3 PegTopCentreL{ 0.0, 0.143, -0.0713 };
		double PegForeAftM = 0.057;     // cleated plate, fore-aft [typical, confirm]
		double PegOutwardM = 0.085;     // outward from the mount [typical, confirm]
		double PegFriction = 1.0;       // boot sole on serrated steel [typical, confirm]

		/** Seat top: flat 486.8-490.2 mm above the pivot from x = -437 to +120 mm, then rising onto
		 *  the tank cover [measured, photo]. Modelled as the flat part. */
		double SeatTopZ = 0.489;
		double SeatRearX = -0.4366;
		double SeatFrontX = 0.1202;
		double SeatHalfWidth = 0.110;   // 220 mm where the rider sits [typical, confirm]
		double SeatFriction = 0.8;      // gripper cover on MX pants [typical, confirm]

		/** The bodywork at the knees: 290 mm across where the shroud meets the tank cover
		 *  [measured, top photo +-10 %], centred at x 300, z 500 mm [measured, +-20 mm]. */
		double ShroudHalfWidth = 0.145;
		double ShroudX0 = 0.000, ShroudX1 = 0.450;   // where a knee can find it [typical, confirm]
		double ShroudZ0 = 0.250, ShroudZ1 = 0.650;
		double ShroudFriction = 0.5;    // pants / brace on plastic [typical, confirm]

		/** Ground under the bike at full extension (Chassis PlaceOnGround(0, 0)). */
		double GroundZ = -0.5205;       // pivot 520.5 mm up [derived, Chassis]
		double RearContactX = -0.5568;
		double FrontContactX = 0.9275;

		// ---- Steering ----
		/** Steering axis: through the top-clamp centre, leaning back from the frame's z by
		 *  26.74 deg (27.0 deg rake to the ground at static sag) [derived, Chassis BuildChassis]. */
		FVec3 TopClampInFrame{ 0.453159, 0.0, 0.6554 };
		double RakeRad = 26.742 * 3.14159265358979323846 / 180.0;
		/** Left grip centre in FRAME coords, straight ahead: half the 825 mm bar less half a grip
		 *  [manual + typical]; x, z [measured, photo +-8 mm]. */
		FVec3 GripCentreFrameL{ 0.4018, 0.3475, 0.7693 };
		FVec3 GripAxisOutL{ -0.12, 0.99, 0.05 };       // outward bar axis, frame coords, sweep and up-sweep [typical, confirm]
		double GripRadiusM = 0.016;     // 32 mm grip [typical, confirm]
		double GripHalfLengthM = 0.065; // 130 mm grip [typical, confirm]
		double GripFriction = 1.0;      // glove on grip rubber [typical, confirm]
		double ThrottleMaxTwistRad = 1.40;            // closed to wide open [typical, confirm]

		/** Steering frame -> frame body rotation at zero steer: about y by -rake. */
		FQuatD SteeringToFrame() const;
		/** A steering-frame point in frame coords, at zero steer. */
		FVec3 SteeringPointInFrame(const FVec3& P) const;
		/** A frame point (straight ahead) in steering-frame coords. */
		FVec3 FramePointInSteering(const FVec3& P) const;
	};

	/** What the rider does to the bike's controls (outputs), in the bike's units. */
	struct FRiderControlOutput
	{
		double FrontBrakeLeverForceN = 0.0;   // at the lever's finger radius
		double RearBrakePedalForceN = 0.0;    // boot on the pedal
		double ThrottleTwistRad = 0.0;        // grip rotation from the closed stop
		double ClutchLeverForceN = 0.0;       // at the lever
		int ShiftEvent = 0;                   // +1 up, -1 down, 0 none (one substep)
		double ShiftBootForceN = 0.0;         // the force that made the shift
	};

	/** The bike's side of the controls (inputs to the rider), when the bike provides them. */
	struct FBikeControlFeedback
	{
		double ThrottleReturnTorqueNm = 0.0;  // the drum's return spring, felt by the right wrist
	};

	/** Which multibody bodies the rider touches. On a test rig both can be the same body. */
	struct FBikeLink
	{
		int FrameBody = -1;
		int SteeringBody = -1;
		/** Steering-frame -> steering-body-frame, for when the steering body's own frame
		 *  is not the steering frame of FBikeTouchSpec (on a rig it is the frame body). */
		FQuatD SteeringFrameInBody;
		FVec3 SteeringOriginInBody;
	};
}
