// RiderMuscles.cpp — impedance, strength limits, passive range. Engine-free.

#include "Bike/Rider/RiderMuscles.h"

#include "Bike/Common/BikeCommon.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Rider
{
	void AnatomicalState(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& State,
		ESeg S, double Angle[3], double Rate[3])
	{
		const FJointSpec& J = Model.Joints[Idx(S)];
		const int Body = RiderFirst + Idx(S);
		const int Off = MB.DofOffset(Body);
		if (J.NumAxes == 1)
		{
			Angle[0] = J.Axis[0].Sign * State.Coord[Body];
			Rate[0] = J.Axis[0].Sign * State.Qd[Off];
			Angle[1] = Angle[2] = Rate[1] = Rate[2] = 0.0;
			return;
		}
		double C[3];
		JointCoords(J, State.Rot[Body].ToMatrix(), C);
		const FMat3 Jac = JointRateJacobianChild(J.Param, C);
		const FVec3 W{ State.Qd[Off], State.Qd[Off + 1], State.Qd[Off + 2] };
		FVec3 CRate;
		if (std::fabs(Jac.Determinant()) > 1.0e-3)
		{
			CRate = Jac.Inverse() * W;   // components in slot order (Y, X, Z)
		}
		for (int K = 0; K < 3; ++K)
		{
			Angle[K] = J.Axis[K].Sign * C[K];
			Rate[K] = J.Axis[K].Sign * CRate[K];
		}
	}

	void AddAnatomicalTorque(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& State,
		ESeg S, const double Q[3], std::vector<double>& Tau)
	{
		const FJointSpec& J = Model.Joints[Idx(S)];
		const int Body = RiderFirst + Idx(S);
		const int Off = MB.DofOffset(Body);
		if (J.NumAxes == 1)
		{
			Tau[Off] += J.Axis[0].Sign * Q[0];
			return;
		}
		// Joint-coordinate generalised forces, then tau (child coords) with Q_C = J^T tau.
		const FVec3 QE{ J.Axis[0].Sign * Q[0], J.Axis[1].Sign * Q[1], J.Axis[2].Sign * Q[2] };
		double C[3];
		JointCoords(J, State.Rot[Body].ToMatrix(), C);
		const FMat3 Jac = JointRateJacobianChild(J.Param, C);
		FVec3 T;
		if (std::fabs(Jac.Determinant()) > 0.05)
		{
			T = Jac.Transposed().Inverse() * QE;
		}
		else
		{
			T = Jac * QE;   // near gimbal lock: apply about the Euler axes directly
		}
		Tau[Off] += T.X;
		Tau[Off + 1] += T.Y;
		Tau[Off + 2] += T.Z;
	}

	double FRiderMuscles::Stiffness(const FJointAxis& Axis, double Act) const
	{
		return Tuning.StiffnessPerTorque * Act * (Axis.Pos.IsoNm + Axis.Neg.IsoNm);
	}

	double FRiderMuscles::Damping(const FJointAxis& Axis, double Act) const
	{
		return Act * (Axis.Pos.IsoNm * std::fabs(Axis.Pos.VelocitySlopeAtZero())
			+ Axis.Neg.IsoNm * std::fabs(Axis.Neg.VelocitySlopeAtZero()));
	}

	void FRiderMuscles::Torques(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& S,
		const FJointCommand& Cmd, double Weight, std::vector<double>& Tau, FMuscleReport* Report) const
	{
		const double ScaleRad = Tuning.PassiveScaleDeg * DaBike::KDegToRad;
		const double PassiveDenom = std::exp(15.0 / Tuning.PassiveScaleDeg) - 1.0;
		for (int I = 1; I < KNumSeg; ++I)
		{
			const ESeg Seg = static_cast<ESeg>(I);
			const FJointSpec& J = Model.Joints[I];
			double A[3], Ad[3];
			AnatomicalState(Model, RiderFirst, MB, S, Seg, A, Ad);
			const double Act = State.Activation[I];
			double Q[3] = { 0, 0, 0 };
			for (int K = 0; K < J.NumAxes; ++K)
			{
				const FJointAxis& Ax = J.Axis[K];
				const double Kp = Stiffness(Ax, Act);
				// A segment between two damped joints feels both: each joint gets half the limit.
				const double Kd = std::min(Damping(Ax, Act) + Tuning.ReflexDampingS * Kp,
					0.5 * Tuning.DampingStepLimit * Model.LocalInertia[I][K] / Tuning.StepS);
				const double Want = Kp * (Cmd.Target[I][K] - A[K]) - Kd * Ad[K] + Cmd.Feedforward[I][K] + State.Adapt[I][K];
				const double PosMax = Ax.Pos.Available(A[K], Ad[K]);
				const double NegMax = Ax.Neg.Available(A[K], -Ad[K]);
				const double Muscle = std::clamp(Want, -NegMax, PosMax);
				// Ligaments and capsule past the range: exponential, reaching the mean strength 15 deg out.
				const double M0 = Tuning.PassiveAt15DegFrac * 0.5 * (Ax.Pos.IsoNm + Ax.Neg.IsoNm) / PassiveDenom;
				double Passive = 0.0;
				if (A[K] > Ax.RomHiRad)
				{
					const double Kexp = M0 * (std::exp((A[K] - Ax.RomHiRad) / ScaleRad) - 1.0);
					Passive = -Kexp - (Ad[K] > 0.0 ? Ad[K] * Kexp * 0.05 : 0.0);
				}
				else if (A[K] < Ax.RomLoRad)
				{
					const double Kexp = M0 * (std::exp((Ax.RomLoRad - A[K]) / ScaleRad) - 1.0);
					Passive = Kexp - (Ad[K] < 0.0 ? Ad[K] * Kexp * 0.05 : 0.0);
				}
				Q[K] = Muscle + Passive;
				if (Report)
				{
					Report->Torque[I][K] += Weight * Q[K];
					const double Avail = Want >= 0.0 ? PosMax : NegMax;
					Report->Saturation[I][K] += Weight * (Avail > 1.0e-9 ? std::fabs(Muscle) / Avail : 1.0);
				}
			}
			AddAnatomicalTorque(Model, RiderFirst, MB, S, Seg, Q, Tau);
		}
	}

	void FRiderMuscles::EndSubstep(const FRiderModel& Model, int RiderFirst, const FMultibody& MB, const FMultibodyState& S,
		const FJointCommand& Cmd, double Dt)
	{
		for (int I = 1; I < KNumSeg; ++I)
		{
			// Activation follows the command with Thelen's time constants.
			const double Want = std::clamp(Cmd.Activation[I], 0.01, 1.0);
			const double Tau = Want > State.Activation[I] ? Tuning.ActivationTauS : Tuning.DeactivationTauS;
			State.Activation[I] += (Want - State.Activation[I]) * (1.0 - std::exp(-Dt / Tau));

			const FJointSpec& J = Model.Joints[I];
			double A[3], Ad[3];
			AnatomicalState(Model, RiderFirst, MB, S, static_cast<ESeg>(I), A, Ad);
			for (int K = 0; K < J.NumAxes; ++K)
			{
				const FJointAxis& Ax = J.Axis[K];
				const double Kp = Stiffness(Ax, State.Activation[I]);
				double& Ad2 = State.Adapt[I][K];
				Ad2 += Kp * (Cmd.Target[I][K] - A[K]) * Dt / Tuning.AdaptTimeS;
				Ad2 = std::clamp(Ad2, -Tuning.AdaptLimitFrac * Ax.Neg.IsoNm, Tuning.AdaptLimitFrac * Ax.Pos.IsoNm);
			}
		}
	}
}
