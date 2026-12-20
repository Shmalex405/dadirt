// ChassisMass.h — masses, centres of gravity and inertias: the bike part by
// part, the rider segment by segment, and their sum at any suspension pose.
//
// The bike's 107 kg [manual] wet mass is built up from its parts. Few part
// masses are published, so most are physically argued estimates tagged
// [typical, confirm]; the list is closed against the manual's total by one
// "remainder" line (fasteners, hoses, cables, guards), which the mass bench
// checks stays small. Positions are frame coordinates at full extension
// (ChassisFrame.h), read off the scaled launch photo where the part is
// visible. Parts that move with the suspension are moved by ItemPositionAt.
//
// The rider is Winter's anthropometric model (D. A. Winter, Biomechanics and
// Motor Control of Human Movement, 4th ed. 2009, Table 4.1 and Fig. 4.1, after
// Dempster): segment masses, lengths and centre-of-mass positions as fractions
// of body mass and height, posed on the bike's touch points by solving the
// leg and arm as two-link chains.

#pragma once

#include "Bike/Chassis/ChassisGeometry.h"

#include <array>
#include <vector>

namespace DaBike::Chassis
{
	/** Which rigid body of the multibody bike a part belongs to. */
	enum class EMassBody : int
	{
		Frame = 0,        // sprung: frame, engine, fuel, bodywork, shock
		Steering,         // sprung, turns with the bars: clamps, bars, fork uppers
		ForkLower,        // unsprung front: inner tubes, axle brackets, caliper
		FrontWheel,
		Swingarm,         // unsprung rear: swingarm, caliper, chain guide
		RearWheel,
		RelayArm,
		ConnectingRod,
		Count
	};

	const char* MassBodyName(EMassBody Body);

	struct FMassItem
	{
		const char* Name = "";
		EMassBody Body = EMassBody::Frame;
		double MassKg = 0.0;
		FVec2 CoG;                    // frame coords at full extension
		FVec3 SizeM;                  // bounding box, for its own inertia (and for drawing)
		double OwnIyyKgM2 = -1.0;     // own pitch inertia if known; < 0 means: from the box
		const char* Source = "";
	};

	/** Spin and diametral inertia of the wheels; owned by the Wheel area, used
	 *  here for the steering inertia. [typical, confirm] ring-and-hub build-up:
	 *  front 3.8 kg tyre + tube + rim at r ~ 0.30 m -> 0.50 kg m^2; rear 5.5 kg
	 *  tyre + tube + rim at r ~ 0.29 m -> 0.64 kg m^2. Diametral ~ half (thin ring). */
	struct FWheelInertiaSpec
	{
		double FrontSpinKgM2 = 0.50;
		double RearSpinKgM2 = 0.64;
	};

	struct FBikeMassSpec
	{
		double WetMassKg = 107.0;     // [manual] full oil, coolant and 6.2 L fuel
		FWheelInertiaSpec Wheels;
	};

	/** The reference bike's parts, placed on the built chassis. */
	std::vector<FMassItem> ReferenceBikeParts(const FChassis& C, const FBikeMassSpec& Spec);

	/** A part's CoG at a pose (frame coords). Pure. */
	FVec2 ItemPositionAt(const FChassis& C, const FMassItem& Item, double ForkTravelM, double RearWheelTravelM);

	/** Own pitch inertia (about its CoG, about y). */
	double ItemOwnIyy(const FMassItem& Item);

	/** One body's lumped properties at a pose. */
	struct FBodyMass
	{
		double MassKg = 0.0;
		FVec2 CoG;                    // frame coords
		double IyyKgM2 = 0.0;         // about its own CoG, about y
	};

	struct FBikeMassProps
	{
		std::array<FBodyMass, static_cast<int>(EMassBody::Count)> Bodies{};
		double TotalKg = 0.0;
		double SprungKg = 0.0;        // Frame + Steering
		double UnsprungFrontKg = 0.0; // ForkLower + FrontWheel
		double UnsprungRearKg = 0.0;  // Swingarm + RearWheel + RelayArm + ConnectingRod
		FVec2 CoG;                    // frame coords
		double IyyKgM2 = 0.0;         // whole bike frozen rigid, about its CoG (wheel spin excluded: free bearings)
	};

	FBikeMassProps ComputeBikeMass(const FChassis& C, const std::vector<FMassItem>& Parts, double ForkTravelM, double RearWheelTravelM);

	// -----------------------------------------------------------------------
	// Rider
	// -----------------------------------------------------------------------

	enum class ERiderPosture : int { Seated, Standing };

	struct FRiderSpec
	{
		double MassKg = 80.0;               // in riding gear [typical, confirm]: JBI rates the stock 54 N/mm spring for
		                                    // 70-77 kg in everyday clothes; MX gear (helmet, boots, armour) adds ~6-8 kg
		double HeightM = 1.78;              // [typical, confirm]
		double HipAboveSeatM = 0.09;        // hip joint above the seat surface, sitting on the ischial tuberosities [typical, confirm]
		double SeatedHipX = -0.05;          // frame x of the hip when seated: forward on the seat, 0.17 m behind the tank junction [typical, confirm]
		double StandingHipX = -0.03;        // standing "attack position": hips just behind the pegs [typical, confirm]
		double StandingKneeFlexRad = 35.0 * KDegToRad; // knee bend standing [typical, confirm]
		double ArmReachFraction = 0.75;     // shoulder-to-wrist distance over full arm length: elbows bent ~100 deg [typical, confirm]
		double AnkleBehindBallFrac = 0.075; // ankle joint behind the ball of the foot, fraction of height (Winter Fig. 4.1 foot proportions)
		double AnkleAboveSoleFrac = 0.039;  // ankle joint above the sole, fraction of height (Winter Fig. 4.1)
		double BootSoleAndPegM = 0.030;     // boot sole thickness plus peg top above its centre [typical, confirm]
	};

	/** The rider posed on the bike, frame coords (side view; both arms and legs
	 *  sit in the same side-view positions, mirrored left-right). */
	struct FRiderPose
	{
		ERiderPosture Posture = ERiderPosture::Seated;
		FVec2 Hip, Knee, Ankle, Ball, Shoulder, Elbow, Wrist, Grip, Head;
		double TrunkLeanRad = 0.0;          // forward from the frame's z axis
		double KneeAngleRad = 0.0;          // interior angle thigh-shank (180 deg = straight)
		double ElbowAngleRad = 0.0;         // interior angle upper arm-forearm
		FVec2 CoG;
		double MassKg = 0.0;
		double IyyKgM2 = 0.0;               // about its own CoG
	};

	FRiderPose PoseRider(const FChassis& C, const FRiderSpec& Rider, ERiderPosture Posture);

	/** Bike plus (optionally) rider at a pose: total mass, CoG in frame coords. */
	struct FSystemMass
	{
		double MassKg = 0.0;
		FVec2 CoG;                    // frame coords
		double IyyKgM2 = 0.0;         // about CoG, everything frozen to the frame
	};
	FSystemMass CombineWithRider(const FBikeMassProps& Bike, const FRiderPose* Rider);

	/** Front assembly (steering + fork lowers + front wheel) about the steering axis. */
	struct FSteeringInertia
	{
		double MassKg = 0.0;
		double AxisInertiaKgM2 = 0.0;           // about the steering axis
		double CoGOffsetFromAxisM = 0.0;        // CoG ahead of the axis, square to it
		double SteeringOnlyKgM2 = 0.0;          // clamps, bars, fork uppers alone
	};
	FSteeringInertia SteeringAxisInertia(const FChassis& C, const std::vector<FMassItem>& Parts, const FBikeMassSpec& Spec, double ForkTravelM);
}
