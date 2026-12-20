// RiderSystem.h — one rider: body, contacts, muscles and brain, ready to be
// put into the shared multibody next to a bike.
//
// How the bike uses it (docs/bike/README.md rule 8):
//   1. MB.Append(Rider.Model.Body.Bodies) -> RiderFirst; Rider.Attach(RiderFirst, Link).
//   2. Rider.PlaceOnBike(...) once: the rider is put in a planned posture, at
//      rest relative to the frame, boots on the pegs and hands on the grips.
//   3. Every RK4 stage: Rider.StageForces(...) (pure: muscle torques into Tau,
//      contact forces into Fext for the rider's AND the bike's bodies).
//   4. Every substep, after the integrator: Rider.EndSubstep(...) (contacts
//      slide, muscles adapt, the brain plans the next substep from the pad).
//   Rider.Plan.Controls is what the rider does to the levers, pedal, throttle
//   and shifter, in the bike's units.

#pragma once

#include "Bike/Rider/RiderControl.h"

namespace DaBike::Rider
{
	/** Static load sharing of a settled posture. Rider.md 6. */
	struct FRiderLoads
	{
		FVec3 Peg[2];        // N, force of the rider ON the bike at each peg (world)
		FVec3 Grip[2];
		FVec3 Seat;          // both buttocks
		FVec3 Knee[2];
		FVec3 Total;
		FVec3 ComFrame;      // rider CoM in frame-body coords, m
		FMat3 InertiaCom;    // rider inertia about his own CoM, frame axes, kg m^2
	};

	class FRiderSystem
	{
	public:
		FRiderModel Model;
		FRiderContacts Contacts;
		FRiderMuscles Muscles;
		FRiderBrain Brain;
		FRiderPlan Plan;

		int RiderFirst = 0;
		FBikeLink Link;

		/** Reports from the last substep (stage-weighted). */
		FContactReport ContactReport;
		FMuscleReport MuscleReport;

		explicit FRiderSystem(const FRiderSpec& Spec = FRiderSpec());

		/** Also tells the muscles the integrator's step (their damping limit). */
		void Attach(int InRiderFirst, const FBikeLink& InLink, double StepS = 1.0 / 960.0);

		/** Puts the rider on the bike in Intent's posture, at rest relative to the frame. */
		void PlaceOnBike(const FMultibody& MB, FMultibodyState& S, FMultibodyScratch& Kin, const FRiderIntent& Intent,
			const FVec3& Gravity);

		/** Pure. Adds muscle torques and every contact force (rider and bike bodies). */
		void StageForces(const FMultibody& MB, const FMultibodyState& S, const FMultibodyScratch& Kin, double Weight,
			std::vector<double>& Tau, std::vector<FSVec>& Fext);

		/** Once per substep, Kin = forward kinematics of the final state. */
		void EndSubstep(const FMultibody& MB, const FMultibodyState& S, const FMultibodyScratch& Kin, const FPadState& Pad,
			const FVec3& Gravity, double Dt);

		/** Loads, CoM and inertia from the last substep's report. */
		FRiderLoads Loads(const FMultibody& MB, const FMultibodyScratch& Kin) const;

	private:
		FContactReport StageContactReport;
		FMuscleReport StageMuscleReport;
	};
}
