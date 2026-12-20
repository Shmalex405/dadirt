// RiderBody.h — the rider as a real person: sixteen rigid segments with the
// masses, lengths and inertias of a measured human body, his riding gear on
// the right segments, and anatomical joints with published ranges of motion
// and strength.
//
// Every segment number is de Leva (1996), "Adjustments to Zatsiorsky-
// Seluyanov's segment inertia parameters", J Biomech 29(9):1223-1230,
// Table 4 (males), scaled from his reference man (1.741 m, 73.0 kg) to the
// rider's stature (lengths) and body mass (masses). Joint ranges and
// strengths are per anatomical axis; sources beside each row in RiderBody.cpp
// and the table in docs/bike/Rider.md.
//
// Frames. Every segment frame is aligned with the world in the reference
// pose: standing upright, facing +x, arms hanging at the sides, palms forward
// (the anatomical position). x forward, y left, z up, metres. Each segment's
// origin is its proximal joint centre; the pelvis (the root) has its origin
// at the mid-point of the two hip joint centres.

#pragma once

#include "Bike/Rider/RiderMultibody.h"

#include <array>
#include <cstdint>
#include <vector>

namespace DaBike::Rider
{
	/** The segments, parents before children (the multibody needs that order). */
	enum class ESeg : uint8_t
	{
		Pelvis,      // lower trunk (de Leva LPT): omphalion to mid-hip
		Abdomen,     // middle trunk (MPT): xiphoid to omphalion
		Thorax,      // upper trunk (UPT): cervicale to xiphoid
		Head,        // head and neck: vertex to cervicale
		UpperArmL, ForearmL, HandL,
		UpperArmR, ForearmR, HandR,
		ThighL, ShankL, FootL,
		ThighR, ShankR, FootR,
		Count
	};
	inline constexpr int KNumSeg = static_cast<int>(ESeg::Count);
	inline int Idx(ESeg S) { return static_cast<int>(S); }

	enum class ESide : uint8_t { Left, Right };

	/** One row of de Leva's Table 4: a segment of the reference man. */
	struct FSegmentRow
	{
		const char* Name;
		const char* Endpoints;   // origin endpoint first; CoM % is measured from it
		double LengthMm;         // reference man, 1741 mm stature
		double MassPct;          // % of body mass
		double ComPct;           // % of length from the origin endpoint
		double RSagPct;          // radius of gyration about the sagittal (anteroposterior) axis, % of length
		double RTransPct;        // about the transverse (mediolateral) axis
		double RLongPct;         // about the longitudinal axis
	};

	/** A piece of riding gear: mass carried by one segment. */
	struct FGearItem
	{
		const char* Name = "";
		ESeg Segment = ESeg::Head;
		double MassKg = 0.0;
		FVec3 ComInSegment;          // m, segment frame (reference pose)
		FVec3 RadiusOfGyrationM;     // about its own CoM, segment axes
		const char* Source = "";
	};

	/** The person and what he wears. Defaults: the reference rider (Rider.md section 2). */
	struct FRiderSpec
	{
		// Pooled mean of three competitive MX samples, n = 26 (Konttinen 2005,
		// Ascensao 2007, Simoes 2016): 24.9 yr, 174.1 cm, 71.7 kg. [measured] Rider.md 2.1
		double StatureM = 1.75;
		double BodyMassKg = 72.0;          // nude body mass

		// Whole-body geometry de Leva does not give (fractions of stature unless named).
		double AnkleHeightFrac = 0.0415;     // lateral malleolus above the floor: ANSUR II 72.9 mm / 1756 mm [measured]
		double HipWidthFrac = 0.108;         // between hip joint centres: Hara 2016 HJC-Y on de Leva's 255.7 mm inter-ASIS = 188 mm / 1741 [derived]
		double ShoulderWidthFrac = 0.192;    // between glenohumeral centres: ANSUR II biacromial 0.237 H less 39 mm a side [typical, confirm]
		double ShoulderHeightFrac = 0.800;   // glenohumeral centre: acromion (~0.82 H) less 34.5 mm (de Leva Table 2) [typical, confirm]
		double HeelBehindAnkleFrac = 0.20;   // heel behind the ankle, fraction of foot length [typical, confirm]
		double BallOfFootFrac = 0.741;       // first MTP from the heel: ANSUR II 200.9 / 271.2 mm [derived]
		double FootWidthM = 0.10;            // across the metatarsal heads [typical, confirm]

		// Riding boots: they lengthen and raise the foot and stiffen the ankle.
		double BootSoleM = 0.025;            // sole + insole under the foot [typical, confirm]; Sidi Crossfire 3 heel 41 mm [secondary]
		double BootToeExtraM = 0.035;        // boot toe beyond the toe tip [typical, confirm]
		double BootHeelExtraM = 0.025;       // boot heel behind the heel [typical, confirm]
		double BootSoleWidthM = 0.115;       // [typical, confirm]
		// MX boots stop the ankle with hinges; no maker publishes the stop angles. [typical, confirm]
		double BootDorsiflexionDeg = 10.0;
		double BootPlantarflexionDeg = 25.0;
		double BootInversionEversionDeg = 8.0;

		std::vector<FGearItem> Gear;         // filled by DefaultGear() if left empty

		static std::vector<FGearItem> DefaultGear(double StatureM);
	};

	/**
	 * Maximum voluntary torque in one direction of one anatomical axis:
	 *   T(theta, w) = Iso * angle(theta) * velocity(w)
	 * Where Anderson, Madigan & Nussbaum (2007) measured the joint (hip, knee,
	 * ankle), their fitted surfaces are used exactly: angle = cos(C2 (theta - C3)),
	 * velocity = [2 C4 C5 + w (C5 - 3 C4)] / [2 C4 C5 + w (2 C5 - 4 C4)] for
	 * concentric w >= 0, times (1 - C6 w) eccentric, with theta their angle
	 * (flexion and dorsiflexion positive, the same as ours). Elsewhere the angle
	 * factor is 1 and velocity is Hill's hyperbola with a/F0 = 0.25 and an
	 * eccentric ceiling of 1.4 (Thelen 2003, OpenSim defaults).
	 */
	struct FStrength
	{
		double IsoNm = 0.0;            // peak isometric torque (Anderson: C1 x m g h)
		double C2 = 0.0, C3 = 0.0;     // angle shape; C2 = 0 means flat
		double C4 = 0.0, C5 = 0.0;     // rad/s to 75 % and 50 % of isometric (Anderson); 0 = Hill
		double C6 = 0.0;               // eccentric rise per rad/s (Anderson)
		double OmegaMaxRadS = 12.0;    // Hill only: unloaded joint speed [typical, confirm]
		const char* Source = "";

		/** Torque available at anatomical angle Theta (rad), shortening at W rad/s (negative: lengthening). */
		double Available(double Theta, double W) const;
		/** Slope of the velocity factor at zero speed, per rad/s (negative): muscle damping per newton metre. */
		double VelocitySlopeAtZero() const;
	};

	/** One anatomical axis of a joint: its name, range and strength. */
	struct FJointAxis
	{
		const char* PosName = "";        // what a positive angle is called (flexion, abduction, ...)
		const char* NegName = "";        // and a negative one (extension, adduction, ...)
		double Sign = 1.0;               // anatomical angle = Sign * Euler angle (or joint angle)
		double RomLoRad = 0.0;           // active range, anatomical sign
		double RomHiRad = 0.0;
		FStrength Pos;                   // torque driving the positive direction
		FStrength Neg;                   // driving the negative direction (positive number)
		const char* RomSource = "";
	};

	/**
	 * How a ball joint's rotation is split into three anatomical angles. Both put
	 * the angles in the same slots: [0] about the mediolateral axis (flexion),
	 * [1] about the anteroposterior axis (ab/adduction), [2] about the long axis.
	 * - EulerYXZ: intrinsic Y, X', Z''. Clinical and exact, but undefined when
	 *   the middle angle reaches 90 deg: fine for the hip, spine, neck, wrist and
	 *   ankle, whose ab/adduction never gets there.
	 * - SwingTwist: the long axis swung by a rotation vector (about x and y),
	 *   then a twist about the long axis. Undefined only with the limb turned
	 *   180 deg from the reference: used for the shoulder, whose elbows-up
	 *   riding posture lives near 90 deg of abduction.
	 */
	enum class EJointParam : uint8_t { EulerYXZ, SwingTwist };

	struct FJointSpec
	{
		const char* Name = "";
		int NumAxes = 0;                 // 3 for ball joints, 1 for hinges
		EJointParam Param = EJointParam::EulerYXZ;
		/** Where the angles are measured from, relative to the reference pose (child -> parent).
		 *  The wrist uses the forearm's neutral (thumb up), as clinical ranges do: measured from
		 *  full supination, a palm-down grip sits 100+ deg round and wraps past 180. */
		FQuatD Neutral;
		FJointAxis Axis[3];
	};

	/** Joint coordinates (slot order Y, X, Z) of a child -> parent rotation. */
	void JointCoordsFromMatrix(EJointParam P, const FMat3& R, double C[3]);
	FQuatD JointRotationFromCoords(EJointParam P, const double C[3]);
	/** Columns: the rate of each coordinate as an angular velocity in CHILD coordinates. */
	FMat3 JointRateJacobianChild(EJointParam P, const double C[3]);
	/** Anatomical angles of a ball joint from its rotation matrix. */
	void AnatomicalFromMatrix(const FJointSpec& J, const FMat3& R, double Out[3]);
	/** Joint coordinates (slot order) of a ball joint's rotation, measured from its neutral. */
	void JointCoords(const FJointSpec& J, const FMat3& R, double C[3]);

	/** Contact geometry on the body, in segment frames. */
	struct FBodyContacts
	{
		// Boot sole rectangle under each foot (foot frame): heel x, toe x, half width, sole z.
		double SoleHeelX = 0.0, SoleToeX = 0.0, SoleHalfWidth = 0.0, SoleZ = 0.0;
		double BallOfFootX = 0.0;        // where riders stand on the pegs
		double ArchX = 0.0;              // where they rest when seated
		// Grip: the bar axis across the palm, hand frame (reference pose).
		FVec3 GripCentreInHand;
		FVec3 GripAxisInHand;            // unit, across the palm
		// Sitting: the ischial tuberosities and the soft tissue under them, pelvis frame.
		FVec3 IschialL, IschialR;
		double ButtockRadiusM = 0.0;
		// Knees against the bike: medial femoral condyle + brace, thigh frame.
		FVec3 KneeMedialL, KneeMedialR;
		double KneeRadiusM = 0.0;
	};

	/** The built rider: the multibody, the joint table and the contact geometry. */
	struct FRiderModel
	{
		FRiderSpec Spec;
		FMultibody Body;
		std::array<FJointSpec, KNumSeg> Joints;   // joint between a segment and its parent (Pelvis: none)
		FBodyContacts Contacts;
		double BodyMassKg = 0.0;                  // nude
		double GearMassKg = 0.0;
		double TotalMassKg = 0.0;
		double FootLengthM = 0.0;                 // HEEL-TTIP, scaled
		double SegLengthM[KNumSeg] = {};          // scaled de Leva length of each segment
		double HipHeightM = 0.0;                  // hip joint centre above the boot sole, reference pose
		/** Inertia of everything distal of each joint about that joint's centre, reference pose,
		 *  for rotation about each anatomical slot axis (y, x, z), kg m^2. */
		double DistalInertia[KNumSeg][3] = {};
		/** The lighter of the two segments a joint connects, alone, about that joint: the
		 *  inertia of the fastest motion the joint's damping can excite. */
		double LocalInertia[KNumSeg][3] = {};
	};

	/** de Leva (1996) Table 4, males: the segment rows used by the model. */
	const std::array<FSegmentRow, 11>& DeLevaMale();

	FRiderModel BuildRider(const FRiderSpec& Spec);

	/** Side of a limb segment; the trunk and head count as neither (Left). */
	ESide SideOf(ESeg S);
	const char* SegName(ESeg S);

	/** Anatomical angles of the joint above segment S, from a multibody state. */
	void AnatomicalAngles(const FRiderModel& Model, const FMultibodyState& State, ESeg S, double OutRad[3]);
	/** Joint rotation (child -> parent) from anatomical angles (ball joints). */
	FQuatD JointRotationFromAnatomical(const FRiderModel& Model, ESeg S, const double AnatRad[3]);
}
