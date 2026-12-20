// RiderControl.h — from a two-stick gamepad to what a rider's nervous system
// asks of his muscles.
//
// The pad never moves the body directly. It sets the rider's intent (sit or
// stand, hips forward or back, lean, push or pull on the bars, throttle,
// brakes, clutch, shifts), and the "brain" turns that into a posture plan:
// where the pelvis should be over the bike, how the trunk and head are held,
// and where each hand and boot is. Inverse kinematics turns the plan into
// joint targets; the muscles (RiderMuscles) pull toward them with the
// stiffness, strength and speed of a real person, and the contacts carry the
// load into the bike. So the rider can be late, can be overpowered by a
// landing, and moves the bike only through his hands, boots, seat and knees.
//
// Default mapping (Rider.md 5):
//   left stick X   steer: push one grip, pull the other (bar torque)
//   left stick Y   push the bars away (up) / pull them in (down)
//   right stick Y  hips forward (up) / back (down)
//   right stick X  body lean left / right (weight a peg, hang off the seat)
//   RT  throttle twist      LT  front brake lever
//   LB  rear brake pedal    RB  clutch lever
//   A   shift up            X   shift down
//   B   sit / stand         Y   brace (tense for a landing)

#pragma once

#include "Bike/Rider/RiderBikeInterface.h"
#include "Bike/Rider/RiderContacts.h"
#include "Bike/Rider/RiderMuscles.h"

#include <cstdint>
#include <vector>

namespace DaBike::Rider
{
	namespace EPad
	{
		enum : uint32_t
		{
			A = 1u << 0, B = 1u << 1, X = 1u << 2, Y = 1u << 3,
			LB = 1u << 4, RB = 1u << 5, LS = 1u << 6, RS = 1u << 7,
			Back = 1u << 8, Start = 1u << 9,
			DUp = 1u << 10, DDown = 1u << 11, DLeft = 1u << 12, DRight = 1u << 13,
		};
	}

	/** A standard two-stick pad: sticks -1..1 (up and left positive... see RiderControl.cpp), triggers 0..1. */
	struct FPadState
	{
		double LeftX = 0.0, LeftY = 0.0;     // left stick: +X right, +Y up (pushed away from you)
		double RightX = 0.0, RightY = 0.0;   // right stick: same
		double LeftTrigger = 0.0, RightTrigger = 0.0;
		uint32_t Buttons = 0;
	};

	struct FPadMapping
	{
		double StickDeadzone = 0.12;         // radial dead zone [typical]
		uint32_t RearBrake = EPad::LB;
		uint32_t Clutch = EPad::RB;
		uint32_t ShiftUp = EPad::A;
		uint32_t ShiftDown = EPad::X;
		uint32_t StandToggle = EPad::B;
		uint32_t Brace = EPad::Y;
		uint32_t LegOut = EPad::LS;
	};

	/** What the rider means to do, smoothed by nothing yet: straight from the pad. */
	struct FRiderIntent
	{
		double Steer = 0.0;        // +1 bars turned left (left grip back, right grip forward)
		double BarPush = 0.0;      // +1 push the bars away, -1 pull them in
		double HipForeAft = 0.0;   // +1 hips forward over the tank, -1 back over the fender
		double Lean = 0.0;         // +1 body to the left of the bike
		double Throttle = 0.0;     // 0..1
		double FrontBrake = 0.0;   // 0..1
		double RearBrake = 0.0;    // 0..1
		double Clutch = 0.0;       // 0..1
		bool bStand = true;
		bool bBrace = false;
		bool bLegOut = false;
		int Shift = 0;             // +1 / -1 on the press, else 0
	};

	/** Edge detection and toggles between pad frames. */
	struct FPadLatch
	{
		uint32_t Previous = 0;
		bool bStand = true;
	};

	FRiderIntent MapPad(const FPadState& Pad, const FPadMapping& Map, FPadLatch& Latch);

	/** The riding style: postures and how hard the rider works. Rider.md 4. */
	struct FRiderStyle
	{
		// Seated: on the front of the seat, feet on the arches.
		double SeatHipX = 0.00;              // hip joint centres over the seat, frame x [typical, confirm]
		double SeatTravelM = 0.22;           // right stick slides the hips this far along the seat [typical, confirm]
		double SeatSinkM = 0.015;            // into foam and tissue at rest [typical, confirm]
		double SeatPelvisPitchDeg = 5.0;     // [typical, confirm]
		double SeatThoraxPitchDeg = 25.0;    // [typical, confirm]
		double SeatShare = 0.75;             // of the body weight carried by the seat [typical, confirm]
		// Standing: on the balls of the feet ("weight on the balls of your feet": Red Bull 2023 coaching).
		double StandKneeDeg = 35.0;          // knee flexion [typical, confirm]; MX knee 10-100 deg (Konttinen 2005)
		double StandHipBehindPegM = 0.08;    // hip joint centres behind the pegs [typical, confirm]
		double StandTravelM = 0.14;          // right stick: hips forward / back [typical, confirm]
		double StandPelvisPitchDeg = 30.0;   // [typical, confirm]
		double StandThoraxPitchDeg = 40.0;   // chest over the bars [typical, confirm]
		double HeadPitchDeg = 10.0;          // eyes ahead [typical, confirm]
		double ElbowUpSeated = 0.3;          // pole height for the elbows, seated .. standing ("elbows up")
		double ElbowUpStanding = 0.9;
		double KneeGripM = 0.003;            // knees pressed this far into the bodywork: a light grip [typical, confirm]
		double LeanMaxDeg = 15.0;            // trunk lean relative to the bike [typical, confirm]
		double LeanHipShiftM = 0.06;         // hips sideways at full lean [typical, confirm]
		double BarPushTrunkDeg = 0.0;        // trunk pitch change at full push / pull [typical, confirm]
		/** Push / pull and steer move the HANDS, not just a force: at full stick the hand
		 *  targets sit this far beyond (or short of) the bars along the shoulder-grip line, and
		 *  steer moves them fore and aft in opposite directions. The bars go where the arms
		 *  can take them. [typical, confirm] */
		double ArmReachM = 0.12;
		double SteerReachM = 0.06;
		double StandTimeS = 0.35;            // sit to stand [typical, confirm]
		double MoveTimeS = 0.20;             // hips / lean / push follow the stick [typical, confirm]
		// Bars and controls.
		double SteerForceN = 80.0;           // per grip at full stick [typical, confirm]
		double PushForceN = 120.0;           // per grip at full stick [typical, confirm]
		double FrontLeverMaxN = 120.0;       // two-finger pull [typical, confirm]
		double RearPedalMaxN = 350.0;        // boot on the pedal [typical, confirm]
		double ClutchLeverMaxN = 100.0;      // [typical, confirm]
		double ShiftBootForceN = 80.0;       // [typical, confirm]
		double PedalRiseS = 0.10;            // foot and finger ramp [typical, confirm]
		// Muscle effort (fraction of maximum). Konttinen 2005, A-level riders, flat reference ride:
		// vastus lateralis 8 % standing / 4 % seated; triceps 29 % / 16 %. [measured]
		double LegActStanding = 0.08, LegActSeated = 0.04;
		double ArmActStanding = 0.29, ArmActSeated = 0.16;
		double TrunkAct = 0.10, NeckAct = 0.10;   // [typical, confirm]
		double BraceAct = 0.25;              // all groups when braced [typical, confirm]; 0.45 drives a trunk limit cycle (Rider.md 8)
		double GripRelaxedFrac = 0.15;       // of grip MVC [typical, confirm]
		double GripBracedFrac = 0.60;        // [typical, confirm]; forearm flexors 91 % MVC at landing (Konttinen 2005)
		// Balance: the rider's CoM kept over the pegs along the felt gravity.
		double SenseDelayS = 0.10;           // long-latency / R3 response 75-105 ms (Pruszynski 2009) [measured]
		double BalanceTimeS = 0.30;          // [typical, confirm]
		double BalanceRangeM = 0.20;
		/** Sway damping: the hips are moved against the body's (delayed) drift over the
		 *  pegs, target shift = -SwayDampS x CoM velocity. [typical, confirm] */
		double SwayDampS = 0.0;
	};

	/** The plan the brain hands to the muscles and contacts for the next substep. */
	struct FRiderPlan
	{
		FJointCommand Joints;
		FContactDrive Drive;
		FRiderControlOutput Controls;
		FVec3 PelvisTargetFrame;             // m, frame coords
		double Stand = 1.0;                  // 0 seated .. 1 standing, as it is now
	};

	/** Inputs to one planning step. */
	struct FBrainInput
	{
		const FRiderModel* Model = nullptr;
		const FRiderContacts* Contacts = nullptr;
		const FBikeLink* Link = nullptr;
		const FMultibody* MB = nullptr;
		const FMultibodyScratch* Kin = nullptr;
		int RiderFirst = 0;
		FVec3 Gravity{ 0, 0, -9.80665 };
		double Dt = 1.0 / 960.0;
		double ThrottleTwistRad = 0.0;       // what the hand has actually turned
	};

	class FRiderBrain
	{
	public:
		FRiderStyle Style;
		FPadMapping Mapping;
		FPadLatch Latch;

		/** Plans the next substep from the pad and the (delayed) senses. */
		void Step(const FPadState& Pad, const FBrainInput& In, FRiderPlan& Plan);
		/** Plans a posture without time (no smoothing, no delay): for placing a rider on a bike. */
		void PlanStatic(const FRiderIntent& Intent, const FBrainInput& In, FRiderPlan& Plan);

		/** Target segment poses in frame-body coordinates from the last plan, for placement. */
		struct FPoseFrame
		{
			FQuatD Rot[KNumSeg];
			FVec3 Pos[KNumSeg];
		};
		const FPoseFrame& LastPose() const { return Pose; }

	private:
		struct FSmoothed
		{
			double Stand = 1.0, HipForeAft = 0.0, Lean = 0.0, BarPush = 0.0, Steer = 0.0;
			double FrontBrake = 0.0, RearBrake = 0.0, Clutch = 0.0;
			bool bInit = false;
		} Smooth;
		double BalanceX = 0.0;                     // m, pelvis offset from the CoM servo
		std::vector<FVec3> ComHistory;             // rider CoM in frame coords, one per substep
		std::vector<FVec3> GHistory;               // felt gravity (specific force) in frame coords
		std::vector<FVec3> VelHistory;             // rider CoM velocity relative to the bike, frame coords
		FVec3 ComVelSensed;
		int HistoryHead = 0;
		FVec3 LastPegVel;
		bool bHaveLastVel = false;
		FPoseFrame Pose;

		/** bStatic: plan the whole pose from the plan alone (placing a rider). Otherwise the
		 *  arms are aimed from where the chest actually is, so arms and trunk never fight. */
		void Plan(const FRiderIntent& Intent, const FSmoothed& S, const FBrainInput& In, const FVec3& GFrame, FRiderPlan& Out,
			bool bStatic);
	};
}
