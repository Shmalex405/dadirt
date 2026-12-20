// RiderMuscles.h — joint torques from muscles that are as strong, as stiff and
// as quick as a real rider's.
//
// The model, per anatomical axis of every joint (Hogan 1984; Feldman's
// equilibrium-point idea):
//   Q = sat( K (a* - a) - B a' + Qff + Qadapt ) + Qpassive
// - a* is where the nervous system wants the joint (the posture plan), a and
//   a' are where it is and how fast it moves.
// - K is muscle stiffness. It rises in proportion to the torque the muscles
//   carry (Weiss, Hunter & Kearney 1988): K = kappa x act x (T+ + T-), with
//   kappa from Loram & Lakie (2002), whose intrinsic ankle stiffness in quiet
//   standing is 0.91 m g h. act is the co-contraction activation, from EMG
//   measured on motocross riders (Konttinen 2005).
// - B is the muscles' own damping: the slope of the measured force-velocity
//   curve at zero speed times the torque each side carries.
// - sat() is what the muscles can give at this angle and speed (Anderson 2007
//   surfaces for hip, knee and ankle; Hill elsewhere). Nothing can exceed it.
// - Qff is the feed-forward the plan computes (holding the body up, pushing the
//   bars); Qadapt is slow postural adaptation (the set point drifting to hold
//   a posture under a steady load, time constant AdaptTimeS).
// - Qpassive is ligaments and joint capsule beyond the range of motion.
//
// Pure in Torques (RK4 stages); Adapt and activation advance in EndSubstep.

#pragma once

#include "Bike/Rider/RiderBody.h"

#include <array>

namespace DaBike::Rider
{
	struct FMuscleTuning
	{
		/** Joint stiffness per newton metre of muscle torque, rad^-1. Loram & Lakie 2002:
		 *  intrinsic ankle stiffness 0.91 m g h in quiet standing, at the quiet-standing
		 *  ankle torque m g d (CoM 5 cm ahead of the ankles [typical, confirm]):
		 *  kappa = 0.91 h / d = 0.91 x 0.99 / 0.05 = 18. [derived] */
		double StiffnessPerTorque = 18.0;
		double AdaptTimeS = 1.5;              // postural adaptation [typical, confirm]; at 0.4 s it drives a growing sway (bench)
		double AdaptLimitFrac = 0.6;          // of isometric strength [typical, confirm]
		double ActivationTauS = 0.015;        // Thelen 2003 (OpenSim default)
		double DeactivationTauS = 0.050;      // Thelen 2003 (OpenSim default)
		double PassiveScaleDeg = 5.0;         // ligament stiffening beyond the range [typical, confirm]
		double PassiveAt15DegFrac = 1.0;      // passive moment 15 deg past the range, x mean strength [typical, confirm]
		/** The integrator's step. A hand's muscle damping over its own inertia is a 0.4 ms time
		 *  constant, shorter than a 960 Hz step, which no explicit integrator can follow: damping
		 *  is capped at DampingStepLimit x I / step, I the lighter segment at the joint (halved,
		 *  a segment between two joints feels both), which keeps every motion slower than the
		 *  step as it was. Rider.md 3.4. */
		double StepS = 1.0 / 960.0;
		double DampingStepLimit = 0.5;      // 1.0 left a braced pelvis fluttering between hips and spine (bench riderstatic)
		/** Short-latency stretch reflex (R1, 20-45 ms: Pruszynski 2009) as joint damping in
		 *  proportion to stiffness: B_reflex = ReflexDampingS x K. The muscles' own force-velocity
		 *  damping alone leaves a standing rider ringing at several times his mass on a shaker;
		 *  the gain is calibrated against the standing apparent mass (bench ridershaker).
		 *  [calibrated, confirm] */
		double ReflexDampingS = 0.03;
	};

	/** What the plan asks of every joint, anatomical coordinates. */
	struct FJointCommand
	{
		std::array<std::array<double, 3>, KNumSeg> Target{};       // a*, rad
		std::array<std::array<double, 3>, KNumSeg> Feedforward{};  // N m (anatomical generalised force)
		std::array<double, KNumSeg> Activation{};                  // co-contraction 0..1 per joint
	};

	struct FMuscleState
	{
		std::array<std::array<double, 3>, KNumSeg> Adapt{};        // N m
		std::array<double, KNumSeg> Activation{};                  // after activation dynamics
	};

	struct FMuscleReport
	{
		std::array<std::array<double, 3>, KNumSeg> Torque{};       // N m, stage-weighted
		std::array<std::array<double, 3>, KNumSeg> Saturation{};   // |Q| / available, stage-weighted
		void Clear() { *this = FMuscleReport{}; }
	};

	/** Anatomical angles and rates of the joint above segment S (rider-local multibody indices + offset). */
	void AnatomicalState(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& State,
		ESeg S, double Angle[3], double Rate[3]);

	/** Adds anatomical generalised forces Q of the joint above S to Tau. */
	void AddAnatomicalTorque(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& State,
		ESeg S, const double Q[3], std::vector<double>& Tau);

	class FRiderMuscles
	{
	public:
		FMuscleTuning Tuning;
		FMuscleState State;

		void Torques(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& S,
			const FJointCommand& Cmd, double Weight, std::vector<double>& Tau, FMuscleReport* Report) const;

		void EndSubstep(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& S,
			const FJointCommand& Cmd, double Dt);

		/** Stiffness of one anatomical axis at the current activation, N m/rad. */
		double Stiffness(const FJointAxis& Axis, double Act) const;
		/** Damping of one anatomical axis at the current activation, N m s/rad. */
		double Damping(const FJointAxis& Axis, double Act) const;
	};
}
