// RiderContacts.h — the four places a rider touches a motorcycle, as
// physically real compliant contacts with friction.
//
// Each contact is a spring and damper whose stiffness is the soft tissue and
// padding actually between the skeleton and the bike: the boot sole and the
// plantar tissue on a peg, the glove and palm on a grip, the buttocks and the
// seat foam, the knee brace on the shroud. Friction is Coulomb with a stick
// spring (a "bristle"): the anchor is the rider-side material point that is
// stuck to the bike, and it only slides when the spring would exceed mu N.
//
// Rules (docs/bike/README.md rule 8):
// - Contact forces are PURE functions of the stage state (RK4 calls them at
//   trial states). Anchors and grip roll references are slow state, moved once
//   per substep by EndSubstep from the final state.
// - Every force acts at ONE world point on both bodies: +F on the rider body,
//   -F on the bike body, at the same point. Couples (the hand's moment on the
//   grip) are applied +M / -M.

#pragma once

#include "Bike/Rider/RiderBikeInterface.h"
#include "Bike/Rider/RiderBody.h"

#include <array>

namespace DaBike::Rider
{
	/** Stiffness, damping and limits of each interface. Sources: Rider.md 3. */
	struct FContactSpec
	{
		// Boot on peg: sole + plantar soft tissue, spread over the peg's sample points.
		double SoleStiffnessNPerM = 150.0e3;     // whole boot on a full peg [typical, confirm]
		double SoleDampingNsPerM = 400.0;        // [typical, confirm]
		// Hand on grip.
		double GripRadialNPerM = 30.0e3;         // glove + palm tissue [typical, confirm]
		double GripRadialNsPerM = 100.0;
		double GripAxialNPerM = 20.0e3;
		double GripAxialNsPerM = 80.0;
		double GripTiltNmPerRad = 20.0;          // aligning the hand with the bar [typical, confirm]
		double GripTiltNmsPerRad = 0.3;
		double GripRollNmPerRad = 15.0;          // stick spring about the bar axis [typical, confirm]
		double GripRollNmsPerRad = 0.2;
		double GripMaxVoluntaryN = 480.0;        // handgrip MVC, males 20-39 [typical, confirm]
		double GripHoldPerGripForce = 2.0;       // pull-off force per newton of squeeze [typical, confirm]
		double GripMomentArmM = 0.04;            // half a hand width: the couple a squeezed hand resists [typical, confirm]
		double ThrottleReturnTorqueNm = 0.5;     // drum return spring [typical, confirm]; the bike overrides it
		double ThrottleStopNmPerRad = 200.0;
		// Buttocks on seat (per side).
		double SeatStiffnessNPerM = 15.0e3;      // foam + gluteal tissue [typical, confirm]
		double SeatDampingNsPerM = 300.0;
		// Knee on shroud.
		double KneeStiffnessNPerM = 30.0e3;      // brace shell on plastic [typical, confirm]
		double KneeDampingNsPerM = 200.0;
	};

	enum class EContact : uint8_t { PegL, PegR, GripL, GripR, SeatL, SeatR, KneeL, KneeR, Count };
	inline constexpr int KNumContacts = static_cast<int>(EContact::Count);

	/** Peg tread sampled as a grid of points; each can touch the boot sole. */
	inline constexpr int KPegFore = 3;
	inline constexpr int KPegOut = 2;
	inline constexpr int KPegPoints = KPegFore * KPegOut;

	struct FStickAnchor
	{
		bool bActive = false;
		FVec3 Local;     // rider-body coordinates of the material point stuck to the bike
	};

	/** Slow contact state, moved once per substep. */
	struct FContactState
	{
		std::array<FStickAnchor, KPegPoints> PegAnchor[2];
		FStickAnchor SeatAnchor[2];
		FStickAnchor KneeAnchor[2];
		bool bHolding[2] = { true, true };       // hands closed on the grips
		double GripAxialAnchor[2] = { 0.0, 0.0 };// position along the bar the hand is stuck at, m
		double GripRollAnchor[2] = { 0.0, 0.0 }; // hand roll about the bar where it is stuck, rad
		bool bGripRefSet[2] = { false, false };
		double ThrottleClosedRoll = 0.0;         // right hand roll at the closed stop, rad
	};

	/** What each contact did during a step (stage-weighted averages), world frame. */
	struct FContactReport
	{
		std::array<FVec3, KNumContacts> ForceOnRider{};   // N
		std::array<FVec3, KNumContacts> Point{};          // weighted mean point of action, m
		std::array<double, KNumContacts> Weight{};        // weight of the point average
		double ThrottleTwistRad = 0.0;
		bool bGripSaturated[2] = { false, false };
		void Clear() { *this = FContactReport{}; }
	};

	/** The rider-side inputs a contact pass needs beyond the kinematics. */
	struct FContactDrive
	{
		double GripForceN[2] = { 100.0, 100.0 };      // squeeze, from the controller
		double ThrottleReturnTorqueNm = -1.0;         // < 0: use the spec's value
	};

	class FRiderContacts
	{
	public:
		FContactSpec Spec;
		FBikeTouchSpec Touch;
		FContactState State;

		/** Pure: adds every contact force to Fext (rider bodies at RiderFirst.., bike bodies
		 *  per Link) and, if Report is given, accumulates Weight x force into it. */
		void Forces(const FRiderModel& Rider, int RiderFirst, const FBikeLink& Link, const FMultibodyScratch& Kin,
			const FContactDrive& Drive, double Weight, std::vector<FSVec>& Fext, FContactReport* Report) const;

		/** Once per substep, from the final state: slide anchors that exceed friction,
		 *  arm new ones, release lost ones. */
		void EndSubstep(const FRiderModel& Rider, int RiderFirst, const FBikeLink& Link, const FMultibodyScratch& Kin,
			const FContactDrive& Drive);

		/** Grip axis of a hand in world: centre, unit outward axis, and a reference
		 *  vector perpendicular to the axis (steering frame "up"), from the kinematics. */
		void GripWorld(int Side, const FBikeLink& Link, const FMultibodyScratch& Kin, FVec3& Centre, FVec3& AxisOut, FVec3& Ref) const;
		/** Peg tread sample point I of a side in frame-body coords. */
		FVec3 PegPointFrame(int Side, int I) const;

	private:
		void Evaluate(const FRiderModel& Rider, int RiderFirst, const FBikeLink& Link, const FMultibodyScratch& Kin,
			const FContactDrive& Drive, double Weight, std::vector<FSVec>* Fext, FContactReport* Report,
			FContactState* Slide) const;
	};
}
