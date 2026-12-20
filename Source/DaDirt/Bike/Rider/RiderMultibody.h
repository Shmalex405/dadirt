// RiderMultibody.h — a forest of rigid-body trees joined by joints, integrated
// with Featherstone's articulated-body algorithm (ABA) and classical RK4.
//
// Why this and not a physics engine: a rider is sixteen rigid segments in a
// tree and a bike is a frame with wheels, steering, fork and swingarm in
// another. The ABA computes the exact Newton-Euler accelerations of a tree in
// O(n) from joint forces and external forces; several trees side by side (a
// forest) are integrated together, so forces between them (the rider's boots
// on the pegs, hands on the grips) are evaluated at every Runge-Kutta stage
// and stay exactly equal and opposite. Nothing is tuned: the inputs are
// masses, inertias, geometry and forces. Deterministic (same inputs, same
// bits) and allocation-free per step once built.
//
// Generic on purpose: shared by the bike and the rider (docs/bike/README.md
// rule 8). No rider-specific assumptions belong in this file.
//
// Reference: R. Featherstone, "Rigid Body Dynamics Algorithms", Springer 2008,
// chapter 7 (ABA) and chapter 9 (floating bases). Notation follows the book.

#pragma once

#include "Bike/Rider/RiderMath.h"

#include <cstdint>
#include <vector>

namespace DaBike::Rider
{
	enum class EJointType : uint8_t
	{
		Prescribed,   // root only: pose, velocity and acceleration are given (a test rig)
		Free,         // root only: six degrees of freedom, the body floats
		Ball,         // three rotational degrees of freedom (quaternion + body-frame rate)
		Revolute,     // one rotation about Axis; coordinate = angle, rad
		Prismatic,    // one translation along Axis; coordinate = displacement, m
	};

	struct FBodyDef
	{
		const char* Name = "";
		int Parent = -1;                    // -1 for a root; parents come before children
		EJointType Joint = EJointType::Ball;
		FVec3 JointPosInParent;             // joint centre in the parent body frame at zero coordinate, m
		FVec3 Axis{ 0, 1, 0 };              // revolute / prismatic axis, child frame = parent frame at zero (unit)
		double Mass = 0.0;                  // kg
		FVec3 Com;                          // centre of mass in the body frame, m
		FMat3 InertiaCom;                   // about the centre of mass, body axes, kg m^2
	};

	class FMultibody
	{
	public:
		std::vector<FBodyDef> Bodies;

		/** Call once after Bodies is filled: offsets and spatial inertias. */
		void Finalize();

		/** Appends another tree's bodies (parents re-indexed); returns the index of its first body. */
		int Append(const std::vector<FBodyDef>& Tree);

		int NumBodies() const { return static_cast<int>(Bodies.size()); }
		int NumDof() const { return TotalDof; }
		int DofOffset(int Body) const { return Offset[Body]; }
		int DofCount(int Body) const { return Count[Body]; }
		const FMat6& SpatialInertia(int Body) const { return Inertia6[Body]; }
		double TotalMass() const { return MassTotal; }
		bool IsRoot(int Body) const { return Bodies[Body].Parent < 0; }

	private:
		std::vector<int> Offset;
		std::vector<int> Count;
		std::vector<FMat6> Inertia6;
		int TotalDof = 0;
		double MassTotal = 0.0;
	};

	/** Where the forest is and how fast it moves: generalised coordinates. All arrays per body. */
	struct FMultibodyState
	{
		std::vector<FVec3> RootPos;     // roots: body origin in the world, m
		std::vector<FQuatD> Rot;        // roots: body -> world;  Ball: child -> parent
		std::vector<double> Coord;      // Revolute: angle, rad;  Prismatic: displacement, m
		std::vector<FSVec> RootVel;     // Prescribed roots: body-frame spatial velocity
		std::vector<FSVec> RootAcc;     // Prescribed roots: body-frame spatial acceleration
		std::vector<double> Qd;         // generalised velocities, NumDof
										//   Free: [w; v] of the root in its own coordinates
										//   Ball: w of child relative to parent, child coordinates
										//   Revolute / Prismatic: coordinate rate

		void Init(const FMultibody& Model);
	};

	/** Poses and velocities of every body, from a state. */
	struct FBodyKinematics
	{
		FMat3 Rot;        // body -> world
		FVec3 Pos;        // body origin, world
		FSVec Vel;        // spatial velocity, body coords
		FXform XParent;   // parent (or world) -> this body (motion transform)
	};

	/** Work arrays for the ABA, sized once; no allocation per step. */
	struct FMultibodyScratch
	{
		std::vector<FBodyKinematics> Kin;
		std::vector<FSVec> Bias;      // c_i, velocity-product acceleration
		std::vector<FMat6> IA;        // articulated inertia
		std::vector<FSVec> PA;        // articulated bias force
		std::vector<FSVec> Acc;       // spatial acceleration, body coords
		std::vector<double> U;        // 6 x n per body
		std::vector<double> DInv;     // n x n per body
		std::vector<double> SmallU;   // n per body
		std::vector<double> Qdd;      // NumDof

		void Init(const FMultibody& Model);
	};

	/** Fills Scratch.Kin from State. */
	void ForwardKinematics(const FMultibody& Model, const FMultibodyState& State, FMultibodyScratch& Scratch);

	/**
	 * The articulated-body algorithm. Needs ForwardKinematics first (same state).
	 * Tau: generalised forces (NumDof). Fext: per body spatial force in that
	 * body's coordinates about its origin (contacts, anything not gravity).
	 * Gravity: world acceleration of gravity, applied at every centre of mass.
	 * Writes Scratch.Qdd and Scratch.Acc.
	 */
	void ForwardDynamics(const FMultibody& Model, const FMultibodyState& State, const std::vector<double>& Tau,
		const std::vector<FSVec>& Fext, const FVec3& Gravity, FMultibodyScratch& Scratch);

	/** Semi-implicit Euler: Qd += Qdd dt, then positions from the new Qd.
	 *  First order in momentum: a spinning chain at 960 Hz gains 30 % energy in
	 *  a second (bench ridermb). Kept for comparison; use RK4. */
	void IntegrateSemiImplicit(const FMultibody& Model, FMultibodyState& State, const FMultibodyScratch& Scratch, double Dt);

	/**
	 * What drives the forest during a step: forces that depend on the state
	 * (muscles, contacts, springs) are asked for at every Runge-Kutta stage, at
	 * trial states that are then thrown away, so Forces must be pure.
	 */
	class IMultibodyForces
	{
	public:
		virtual ~IMultibodyForces() = default;
		/** Called first at every stage: move Prescribed roots to time T (seconds into the step). */
		virtual void PrepareStage(double T, FMultibodyState& Stage) {}
		/** Generalised forces and external body forces at this stage (both arrive zeroed).
		 *  Weight is the stage's share of the step (1/6, 2/6, 2/6, 1/6): sum Weight x a
		 *  stage quantity to get exactly what the step applied. */
		virtual void Forces(double T, double Weight, const FMultibodyState& Stage, const FMultibodyScratch& Kin,
			std::vector<double>& Tau, std::vector<FSVec>& Fext) = 0;
	};

	/** The derivative of a state (one Runge-Kutta stage). Arrays per body. */
	struct FStateRate
	{
		std::vector<FVec3> RootPosDot;
		std::vector<FQuatD> RotDot;
		std::vector<double> CoordDot;
		std::vector<double> Qdd;
	};

	struct FRK4Work
	{
		FMultibodyScratch Scratch;
		FMultibodyState Stage;
		FStateRate K[4];
		std::vector<double> Tau;
		std::vector<FSVec> Fext;

		void Init(const FMultibody& Model);
	};

	/**
	 * Classical fourth-order Runge-Kutta on the generalised coordinates, with
	 * quaternions integrated as q' = q (0, w) / 2 and renormalised. Fourth order
	 * in momentum and energy: the spinning chain that semi-implicit Euler heats by
	 * 30 % holds to 5e-8 % (bench ridermb). Four ABA evaluations per step.
	 */
	void IntegrateRK4(const FMultibody& Model, FMultibodyState& State, FRK4Work& Work, double Dt,
		const FVec3& Gravity, IMultibodyForces& Forces);

	// ---------------------------------------------------------------------
	// Helpers on top of the kinematics
	// ---------------------------------------------------------------------
	/** Point P (body coords): world position. */
	inline FVec3 WorldPoint(const FBodyKinematics& K, const FVec3& P) { return K.Pos + K.Rot * P; }
	/** World velocity of the body point P (body coords). */
	inline FVec3 WorldPointVelocity(const FBodyKinematics& K, const FVec3& P)
	{
		return K.Rot * (K.Vel.L + Cross(K.Vel.A, P));
	}
	/** World angular velocity of a body. */
	inline FVec3 WorldAngularVelocity(const FBodyKinematics& K) { return K.Rot * K.Vel.A; }
	/** Adds a world force acting at a world point on a body, as a body-frame spatial force. */
	void AddWorldForceAtPoint(const FBodyKinematics& K, const FVec3& ForceWorld, const FVec3& PointWorld, FSVec& FextBody);
	/** Adds a pure world-frame torque to a body. */
	void AddWorldTorque(const FBodyKinematics& K, const FVec3& TorqueWorld, FSVec& FextBody);

	struct FMomentum
	{
		FVec3 Linear;             // kg m/s, world
		FVec3 AngularAboutOrigin; // kg m^2/s, about the world origin
		FVec3 Com;                // m, world
		double Mass = 0.0;
		double KineticEnergy = 0.0;
		double PotentialEnergy = 0.0; // -m g . x of every body
	};
	/** Momentum of bodies [First, Last) (default: all). */
	FMomentum ComputeMomentum(const FMultibody& Model, const FMultibodyScratch& Scratch, const FVec3& Gravity,
		int First = 0, int Last = -1);

	/** Inertia tensor of bodies [First, Last) about the point About (world axes), current pose. */
	FMat3 CompositeInertiaWorld(const FMultibody& Model, const FMultibodyScratch& Scratch, const FVec3& About,
		int First = 0, int Last = -1);
}
