// ChassisGeometry.h — the whole chassis in the side view: steering head,
// fork, swingarm and linkage, sprockets, frame shape; and the helper that
// stands the bike on flat ground at any fork and rear travel.
//
// Frame convention: ChassisFrame.h (origin the swingarm pivot, x forward,
// y left, z up; axes level with the ground when the bike stands topped out).
//
// What is published and what is derived. Yamaha publishes rake 27.0 deg,
// trail 120 mm and wheelbase 1480 mm [manual]. Those are measured with the
// bike standing on its wheels, unladen (its static sag; JIS practice
// [typical, confirm]), not topped out. The front end is therefore DERIVED:
// BuildChassis finds the steering-axis angle in the frame, the total fork
// offset and the front axle position such that, stood on the ground at the
// geometry pose (GeometryPose*TravelM), the bike shows exactly the published
// rake, trail and wheelbase. The rear (pivot, axle, linkage, countershaft) is
// measured on a scaled photo (RearLinkage.h, docs/bike/Chassis.md §2).
//
// Pure functions throughout (README rule 8): nothing here remembers a call.

#pragma once

#include "Bike/Chassis/ChassisFrame.h"
#include "Bike/Chassis/RearLinkage.h"
#include "Bike/Chassis/TouchPoints.h"

namespace DaBike::Chassis
{
	/** Steering head and fork, as published and as built. */
	struct FFrontEndSpec
	{
		// Published geometry, read at the geometry pose (FChassisSpec)
		double RakeRad = 27.0 * KDegToRad;           // [manual] Yamaha Japan "27 deg 00'", Yamaha USA 27.0 (Europe prints 26.9)
		double TrailM = 120.0 * KMmToM;              // [manual] Yamaha Japan and launch press 120 mm (Europe 119, USA 4.7 in)
		double WheelbaseM = 1480.0 * KMmToM;         // [manual] all three regions

		// Triple-clamp offset: steering axis to fork-tube axis, square to both.
		// Not published for 2027 [typical, confirm]: Yamaha YZ-F clamps are sold as
		// 25 mm (aftermarket clamp makers list the stock YZ-F offset as 25 mm).
		double TripleClampOffsetM = 25.0 * KMmToM;

		double ForkTravelM = 310.0 * KMmToM;         // [manual]
		double InnerTubeDiameterM = 48.0 * KMmToM;   // [carry-over manual] KYB SSS 48 mm
		double OuterTubeDiameterM = 60.0 * KMmToM;   // [measured, photo] ~23 px at 2.47 mm/px, +-3 mm

		// Triple clamps: frame height of each clamp's centre on the steering axis at full
		// extension [measured, photo +-5 mm] (top clamp at the bar mount, bottom clamp
		// at its pinch band). The steering head tube runs between them.
		// (The fork tube's top sits 2 mm above the upper clamp as delivered [manual, OSM 2027 p. 4-56].)
		double TopClampHeightM = 655.4 * KMmToM;
		double BottomClampHeightM = 449.8 * KMmToM;

		// The front axle as the photo shows it at full extension, kept only to
		// check the derived front end against (the derivation does not read it).
		FVec2 PhotoFrontAxleAtFullExtension{ 923.0 * KMmToM, -173.1 * KMmToM };
		// The fork tubes' angle to the frame's z axis, measured on the photo between the clamps (+-1 deg)
		double PhotoForkAngleInFrameRad = 27.9 * KDegToRad;
	};

	/** Final drive geometry: what the chain line (anti-squat) reads. */
	struct FDriveSpec
	{
		// Countershaft (front sprocket) centre. Measured on the launch photo
		// "yz4.jpg" (left side, close-up), scaled by the 520 chain's 15.875 mm pitch
		// counted over 20 links: 71 mm ahead of the pivot, 5 mm below it
		// [measured, photo +-8 mm].
		FVec2 CountershaftCentre{ 71.0 * KMmToM, -5.0 * KMmToM };
		int FrontSprocketTeeth = 13;                 // [manual] 2027 final reduction 49/13 (Reference250 §3)
		int RearSprocketTeeth = 49;                  // [manual]
		double ChainPitchM = 15.875 * KMmToM;        // [catalogue] 520 chain: 5/8 in pitch (ISO 606 / ANSI 50 pitch family)
		// The chain's top run rides over the swingarm's chain slider just behind
		// the pivot. Modelled as a circle about the pivot reaching the chain's pitch
		// line: the photo shows the run 34 mm above the pivot centre at full
		// extension [measured, photo +-6 mm].
		double ChainSliderRadiusM = 34.0 * KMmToM;
	};

	/** Frame features that published whole-bike numbers are measured to. */
	struct FFrameShapeSpec
	{
		// Lowest point of the frame (the bottom of the cradle under the engine,
		// where the bike sits on a stand) [measured, photo +-5 mm]
		FVec2 LowestPoint{ 113.3 * KMmToM, -137.4 * KMmToM };
		// Published at the geometry pose, for the checks
		double SeatHeightM = 970.0 * KMmToM;         // [manual] Yamaha Japan/USA (Europe prints 965)
		double GroundClearanceM = 350.0 * KMmToM;    // [manual]
		double OverallHeightM = 1275.0 * KMmToM;     // [manual] to the top of the bars and controls
	};

	struct FChassisSpec
	{
		FFrontEndSpec Front;
		FSwingarmSpec Swingarm;
		FRearLinkageSpec Linkage;
		FDriveSpec Drive;
		FFrameShapeSpec Shape;
		FTouchPointsSpec Touch;

		// Tyre radii, unloaded: 693 and 680 mm diameters, the shared tyre model
		// (SoilPhysics 6b, Reference250 §6). The Wheel area owns the tyre; the
		// multibody passes the loaded radius to PlaceOnGround when it has one.
		double FrontTyreRadiusM = 0.5 * 693.0 * KMmToM;
		double RearTyreRadiusM = 0.5 * 680.0 * KMmToM;

		// The pose Yamaha's geometry numbers are read at: the bike alone on its
		// wheels (static sag), full tank. [derived] by the sag bench from the
		// masses, the linkage and the manual's springs and preloads; the bench
		// checks they agree to 1 mm.
		double GeometryPoseForkTravelM = 32.4 * KMmToM;
		double GeometryPoseRearTravelM = 35.6 * KMmToM;
	};

	/** The chassis, built once from the spec. */
	struct FChassis
	{
		FChassisSpec Spec;
		FRearLinkage Rear;

		// Steering axis, frame-fixed: passes through SteeringAxisPoint, direction
		// SteeringAxisDir (unit, pointing up the axis). Its angle to the frame's z axis:
		double SteeringAxisAngleRad = 0.0;           // [derived] leaning back
		FVec2 SteeringAxisDir;
		FVec2 SteeringAxisPoint;                     // the front axle's foot on the axis at full extension
		double TotalOffsetM = 0.0;                   // [derived] axis to axle, square to the axis
		double AxleLugOffsetM = 0.0;                 // [derived] TotalOffset - TripleClampOffset: the axle bracket puts the axle ahead of the tube
		FVec2 FrontAxleAtFullExtension;              // [derived]
		FVec2 TopClampCentre;                        // on the axis
		FVec2 BottomClampCentre;                     // on the axis
		double ForkLengthAtFullExtensionM = 0.0;     // axle to top-clamp centre, along the axis
		double PivotHeightAtFullExtensionM = 0.0;    // above flat ground, topped out
		double DeriveResidual = 0.0;                 // worst of the three published-number misses after the solve (SI)
	};

	FChassis BuildChassis(const FChassisSpec& Spec);

	/** Front axle (frame coords) at a fork travel: it slides up the steering axis. */
	FVec2 FrontAxleAt(const FChassis& C, double ForkTravelM);
	/** Rear axle (frame coords) at a rear wheel travel. */
	FVec2 RearAxleAt(const FChassis& C, double RearWheelTravelM);

	/** The bike stood on flat ground at given fork and rear travel.
	 *  Ground coordinates: origin on the ground straight below the swingarm
	 *  pivot, x forward along the ground, z up. */
	struct FGroundPose
	{
		double ForkTravelM = 0.0;
		double RearWheelTravelM = 0.0;
		double PitchRad = 0.0;           // frame relative to ground, about +y: positive = nose DOWN
		double PivotHeightM = 0.0;       // frame origin above the ground (the frame's "height")
		FVec2 GroundTangent;             // unit vector along the ground, forward, in FRAME coords
		FVec2 GroundUp;                  // unit ground normal, up, in FRAME coords
		FVec2 GroundOrigin;              // ground point under the pivot, FRAME coords
		FVec2 FrontAxle;                 // frame coords
		FVec2 RearAxle;                  // frame coords
		FVec2 FrontContact;              // frame coords (straight below the axle on the ground)
		FVec2 RearContact;               // frame coords
		double FrontContactX = 0.0;      // ground coords (z = 0)
		double RearContactX = 0.0;       // ground coords (z = 0), negative
		double WheelbaseM = 0.0;         // contact to contact (= axle to axle, along the ground)
		double RakeRad = 0.0;            // steering axis to the ground normal
		double TrailM = 0.0;             // along the ground, contact patch behind where the axis meets the ground
		double NormalTrailM = 0.0;       // square to the steering axis: Trail cos(rake)
	};

	FGroundPose PlaceOnGround(const FChassis& C, double ForkTravelM, double RearWheelTravelM, double FrontRadiusM, double RearRadiusM);
	inline FGroundPose PlaceOnGround(const FChassis& C, double ForkTravelM, double RearWheelTravelM)
	{
		return PlaceOnGround(C, ForkTravelM, RearWheelTravelM, C.Spec.FrontTyreRadiusM, C.Spec.RearTyreRadiusM);
	}

	/** Frame point -> ground coordinates (x along the ground from below the pivot, z height). */
	inline FVec2 FrameToGround(const FGroundPose& P, const FVec2& InFrame)
	{
		const FVec2 D = InFrame - P.GroundOrigin;
		return FVec2(D.Dot(P.GroundTangent), D.Dot(P.GroundUp));
	}
	/** Ground coordinates -> frame point. */
	inline FVec2 GroundToFrame(const FGroundPose& P, const FVec2& InGround)
	{
		return P.GroundOrigin + P.GroundTangent * InGround.X + P.GroundUp * InGround.Z;
	}
	/** A frame direction expressed in ground axes (no translation). */
	inline FVec2 FrameDirToGround(const FGroundPose& P, const FVec2& Dir)
	{
		return FVec2(Dir.Dot(P.GroundTangent), Dir.Dot(P.GroundUp));
	}

	/** A point on the steering assembly (bars, grips, clamps; given straight
	 *  ahead) turned by SteerRad about the steering axis. Positive steer turns
	 *  the front wheel to the left (right-hand rule about the axis, pointing up). */
	FVec3 SteerPoint(const FChassis& C, const FVec3& StraightAhead, double SteerRad);

	/** Steering-axis effects, upright bike (Cossalter, Motorcycle Dynamics, ch. 1):
	 *  the angle the front wheel actually turns on the ground for a handlebar angle,
	 *  and the "flop" lever arm that gravity uses to pull the steering further. */
	inline double KinematicSteerAngleRad(double SteerRad, double RakeRad) { return std::atan(std::tan(SteerRad) * std::cos(RakeRad)); }
	inline double FlopFactorM(double TrailM, double RakeRad) { return TrailM * std::sin(RakeRad) * std::cos(RakeRad); }

	/** Sprocket pitch-circle radius: pitch / (2 sin(pi / teeth)) (ISO 606 geometry). */
	inline double SprocketPitchRadiusM(int Teeth, double PitchM) { return PitchM / (2.0 * std::sin(KPi / static_cast<double>(Teeth))); }
}
