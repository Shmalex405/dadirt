// RiderMultibody.cpp — Featherstone's articulated-body algorithm over a
// forest of trees, and RK4. Engine-free.

#include "Bike/Rider/RiderMultibody.h"

#include <algorithm>

namespace DaBike::Rider
{
	namespace MultibodyDetail
	{
		int DofOf(EJointType Type)
		{
			switch (Type)
			{
			case EJointType::Prescribed: return 0;
			case EJointType::Free: return 6;
			case EJointType::Ball: return 3;
			case EJointType::Revolute: return 1;
			case EJointType::Prismatic: return 1;
			}
			return 0;
		}

		/** Column J of the motion subspace S (child coords) for a body. */
		FSVec SColumn(const FBodyDef& Def, int J)
		{
			FSVec S;
			switch (Def.Joint)
			{
			case EJointType::Free:
				S[J] = 1.0;
				break;
			case EJointType::Ball:
				S.A[J] = 1.0;
				break;
			case EJointType::Revolute:
				S.A = Def.Axis;
				break;
			case EJointType::Prismatic:
				S.L = Def.Axis;
				break;
			case EJointType::Prescribed:
				break;
			}
			return S;
		}

		FQuatD QuatScaleAdd(const FQuatD& A, const FQuatD& B, double S)
		{
			return { A.W + B.W * S, A.X + B.X * S, A.Y + B.Y * S, A.Z + B.Z * S };
		}

		/** dq/dt for a quaternion q and a rate W in the frame q rotates from. */
		FQuatD QuatRate(const FQuatD& Q, const FVec3& W)
		{
			const FQuatD R = Q * FQuatD{ 0.0, W.X, W.Y, W.Z };
			return { 0.5 * R.W, 0.5 * R.X, 0.5 * R.Y, 0.5 * R.Z };
		}

		bool HasQuat(EJointType T) { return T == EJointType::Free || T == EJointType::Ball; }
		bool HasCoord(EJointType T) { return T == EJointType::Revolute || T == EJointType::Prismatic; }
	}

	void FMultibody::Finalize()
	{
		const int N = NumBodies();
		Offset.assign(N, 0);
		Count.assign(N, 0);
		Inertia6.assign(N, FMat6{});
		TotalDof = 0;
		MassTotal = 0.0;
		for (int I = 0; I < N; ++I)
		{
			FBodyDef& Def = Bodies[I];
			if (Def.Joint == EJointType::Revolute || Def.Joint == EJointType::Prismatic)
			{
				Def.Axis = Normalized(Def.Axis);
			}
			Offset[I] = TotalDof;
			Count[I] = MultibodyDetail::DofOf(Def.Joint);
			TotalDof += Count[I];
			Inertia6[I] = RigidBodyInertia(Def.Mass, Def.Com, Def.InertiaCom);
			MassTotal += Def.Mass;
		}
	}

	int FMultibody::Append(const std::vector<FBodyDef>& Tree)
	{
		const int First = NumBodies();
		for (FBodyDef Def : Tree)
		{
			if (Def.Parent >= 0)
			{
				Def.Parent += First;
			}
			Bodies.push_back(Def);
		}
		return First;
	}

	void FMultibodyState::Init(const FMultibody& Model)
	{
		const int N = Model.NumBodies();
		RootPos.assign(N, FVec3{});
		Rot.assign(N, FQuatD::Identity());
		Coord.assign(N, 0.0);
		RootVel.assign(N, FSVec{});
		RootAcc.assign(N, FSVec{});
		Qd.assign(Model.NumDof(), 0.0);
	}

	void FMultibodyScratch::Init(const FMultibody& Model)
	{
		const int N = Model.NumBodies();
		Kin.assign(N, FBodyKinematics{});
		Bias.assign(N, FSVec{});
		IA.assign(N, FMat6{});
		PA.assign(N, FSVec{});
		Acc.assign(N, FSVec{});
		U.assign(N * 36, 0.0);
		DInv.assign(N * 36, 0.0);
		SmallU.assign(N * 6, 0.0);
		Qdd.assign(Model.NumDof(), 0.0);
	}

	void ForwardKinematics(const FMultibody& Model, const FMultibodyState& State, FMultibodyScratch& Scratch)
	{
		const int N = Model.NumBodies();
		for (int I = 0; I < N; ++I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			FBodyKinematics& K = Scratch.Kin[I];
			const int Off = Model.DofOffset(I);
			FSVec VJoint;
			if (Def.Parent < 0)
			{
				const FMat3 R = State.Rot[I].ToMatrix();
				K.Rot = R;
				K.Pos = State.RootPos[I];
				K.XParent.E = R.Transposed();
				K.XParent.R = State.RootPos[I];
				if (Def.Joint == EJointType::Free)
				{
					for (int J = 0; J < 6; ++J)
					{
						VJoint[J] = State.Qd[Off + J];
					}
				}
				else
				{
					VJoint = State.RootVel[I];
				}
				K.Vel = VJoint;
				Scratch.Bias[I] = FSVec{};
				continue;
			}
			const FBodyKinematics& P = Scratch.Kin[Def.Parent];
			FMat3 ChildToParent = FMat3::Identity();
			FVec3 Origin = Def.JointPosInParent;
			switch (Def.Joint)
			{
			case EJointType::Ball:
				ChildToParent = State.Rot[I].ToMatrix();
				VJoint.A = { State.Qd[Off], State.Qd[Off + 1], State.Qd[Off + 2] };
				break;
			case EJointType::Revolute:
				ChildToParent = FQuatD::AxisAngle(Def.Axis, State.Coord[I]).ToMatrix();
				VJoint.A = Def.Axis * State.Qd[Off];
				break;
			case EJointType::Prismatic:
				Origin += Def.Axis * State.Coord[I];
				VJoint.L = Def.Axis * State.Qd[Off];
				break;
			default:
				break;
			}
			K.XParent.E = ChildToParent.Transposed();
			K.XParent.R = Origin;
			K.Rot = P.Rot * ChildToParent;
			K.Pos = P.Pos + P.Rot * Origin;
			K.Vel = K.XParent.ApplyMotion(P.Vel) + VJoint;
			Scratch.Bias[I] = CrossMotion(K.Vel, VJoint);
		}
	}

	void ForwardDynamics(const FMultibody& Model, const FMultibodyState& State, const std::vector<double>& Tau,
		const std::vector<FSVec>& Fext, const FVec3& Gravity, FMultibodyScratch& Scratch)
	{
		const int N = Model.NumBodies();

		// Pass 1: rigid inertias and bias forces (velocity products, gravity, external).
		for (int I = 0; I < N; ++I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			const FBodyKinematics& K = Scratch.Kin[I];
			const FMat6& Ii = Model.SpatialInertia(I);
			Scratch.IA[I] = Ii;
			const FSVec H = Ii * K.Vel;
			const FVec3 Fg = (K.Rot.Transposed() * Gravity) * Def.Mass;
			const FSVec Grav{ Cross(Def.Com, Fg), Fg };
			Scratch.PA[I] = CrossForce(K.Vel, H) - Grav - Fext[I];
		}

		// Pass 2: articulated inertias, leaves to roots.
		for (int I = N - 1; I >= 0; --I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			const int Nd = Model.DofCount(I);
			if (Nd == 0)
			{
				continue;
			}
			const int Off = Model.DofOffset(I);
			double* Ui = &Scratch.U[I * 36];       // column J at Ui[J * 6 .. J * 6 + 5]
			double* Di = &Scratch.DInv[I * 36];    // row-major Nd x Nd, stride 6
			double* ui = &Scratch.SmallU[I * 6];
			const FMat6& IA = Scratch.IA[I];
			const FSVec& PA = Scratch.PA[I];

			FSVec UCol[6];
			double D[6][6] = {};
			for (int J = 0; J < Nd; ++J)
			{
				UCol[J] = IA * MultibodyDetail::SColumn(Def, J);
				for (int R = 0; R < 6; ++R)
				{
					Ui[J * 6 + R] = UCol[J][R];
				}
			}
			for (int A = 0; A < Nd; ++A)
			{
				const FSVec SA = MultibodyDetail::SColumn(Def, A);
				for (int Bc = 0; Bc < Nd; ++Bc)
				{
					D[A][Bc] = DotSV(SA, UCol[Bc]);
				}
				ui[A] = Tau[Off + A] - DotSV(SA, PA);
			}
			double DI[6][6] = {};
			InvertSmall(D, Nd, DI);
			for (int A = 0; A < Nd; ++A)
			{
				for (int Bc = 0; Bc < Nd; ++Bc)
				{
					Di[A * 6 + Bc] = DI[A][Bc];
				}
			}
			if (Def.Parent < 0)
			{
				continue;
			}
			// Ia = IA - U D^-1 U^T ;  pa = pA + Ia c + U D^-1 u
			FMat6 Ia = IA;
			FSVec UDu;
			for (int A = 0; A < Nd; ++A)
			{
				double DuA = 0.0;
				for (int Bc = 0; Bc < Nd; ++Bc)
				{
					DuA += DI[A][Bc] * ui[Bc];
				}
				UDu += UCol[A] * DuA;
				for (int Bc = 0; Bc < Nd; ++Bc)
				{
					const double DAB = DI[A][Bc];
					if (DAB == 0.0)
					{
						continue;
					}
					for (int R = 0; R < 6; ++R)
					{
						const double URA = UCol[A][R] * DAB;
						for (int C = 0; C < 6; ++C)
						{
							Ia.M[R][C] -= URA * UCol[Bc][C];
						}
					}
				}
			}
			const FSVec Pa = PA + Ia * Scratch.Bias[I] + UDu;
			const FMat6 X = Scratch.Kin[I].XParent.ToMat6();
			Scratch.IA[Def.Parent] = Scratch.IA[Def.Parent] + X.Transposed() * (Ia * X);
			Scratch.PA[Def.Parent] += Scratch.Kin[I].XParent.ApplyTransposeForce(Pa);
		}

		// Pass 3: accelerations, roots to leaves.
		for (int I = 0; I < N; ++I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			const int Nd = Model.DofCount(I);
			const int Off = Model.DofOffset(I);
			FSVec APrime;
			if (Def.Parent < 0)
			{
				if (Def.Joint == EJointType::Prescribed)
				{
					Scratch.Acc[I] = State.RootAcc[I];
					continue;
				}
				APrime = FSVec{};   // the world does not accelerate; gravity is a force
			}
			else
			{
				APrime = Scratch.Kin[I].XParent.ApplyMotion(Scratch.Acc[Def.Parent]) + Scratch.Bias[I];
			}
			const double* Ui = &Scratch.U[I * 36];
			const double* Di = &Scratch.DInv[I * 36];
			const double* ui = &Scratch.SmallU[I * 6];
			double Rhs[6];
			for (int A = 0; A < Nd; ++A)
			{
				double UtA = 0.0;
				for (int R = 0; R < 6; ++R)
				{
					UtA += Ui[A * 6 + R] * APrime[R];
				}
				Rhs[A] = ui[A] - UtA;
			}
			FSVec Ai = APrime;
			for (int A = 0; A < Nd; ++A)
			{
				double Q = 0.0;
				for (int Bc = 0; Bc < Nd; ++Bc)
				{
					Q += Di[A * 6 + Bc] * Rhs[Bc];
				}
				Scratch.Qdd[Off + A] = Q;
				Ai += MultibodyDetail::SColumn(Def, A) * Q;
			}
			Scratch.Acc[I] = Ai;
		}
	}

	void IntegrateSemiImplicit(const FMultibody& Model, FMultibodyState& State, const FMultibodyScratch& Scratch, double Dt)
	{
		for (int J = 0; J < Model.NumDof(); ++J)
		{
			State.Qd[J] += Scratch.Qdd[J] * Dt;
		}
		for (int I = 0; I < Model.NumBodies(); ++I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			const int Off = Model.DofOffset(I);
			switch (Def.Joint)
			{
			case EJointType::Free:
			{
				const FVec3 W{ State.Qd[Off], State.Qd[Off + 1], State.Qd[Off + 2] };
				const FVec3 V{ State.Qd[Off + 3], State.Qd[Off + 4], State.Qd[Off + 5] };
				State.RootPos[I] += State.Rot[I].Rotate(V) * Dt;
				State.Rot[I] = (State.Rot[I] * FQuatD::FromRotationVector(W * Dt)).Normalized();
				break;
			}
			case EJointType::Ball:
			{
				const FVec3 W{ State.Qd[Off], State.Qd[Off + 1], State.Qd[Off + 2] };
				State.Rot[I] = (State.Rot[I] * FQuatD::FromRotationVector(W * Dt)).Normalized();
				break;
			}
			case EJointType::Revolute:
			case EJointType::Prismatic:
				State.Coord[I] += State.Qd[Off] * Dt;
				break;
			case EJointType::Prescribed:
				break;   // the caller moves a prescribed root
			}
		}
	}

	namespace MultibodyDetail
	{
		void EvalRate(const FMultibody& Model, FMultibodyState& Stage, FRK4Work& Work, double T, double Weight,
			const FVec3& Gravity, IMultibodyForces& Sys, FStateRate& Out)
		{
			Sys.PrepareStage(T, Stage);
			ForwardKinematics(Model, Stage, Work.Scratch);
			std::fill(Work.Tau.begin(), Work.Tau.end(), 0.0);
			std::fill(Work.Fext.begin(), Work.Fext.end(), FSVec{});
			Sys.Forces(T, Weight, Stage, Work.Scratch, Work.Tau, Work.Fext);
			ForwardDynamics(Model, Stage, Work.Tau, Work.Fext, Gravity, Work.Scratch);
			Out.Qdd = Work.Scratch.Qdd;
			for (int I = 0; I < Model.NumBodies(); ++I)
			{
				const FBodyDef& Def = Model.Bodies[I];
				const int Off = Model.DofOffset(I);
				Out.RootPosDot[I] = {};
				Out.RotDot[I] = { 0, 0, 0, 0 };
				Out.CoordDot[I] = 0.0;
				switch (Def.Joint)
				{
				case EJointType::Free:
				{
					const FVec3 W{ Stage.Qd[Off], Stage.Qd[Off + 1], Stage.Qd[Off + 2] };
					const FVec3 V{ Stage.Qd[Off + 3], Stage.Qd[Off + 4], Stage.Qd[Off + 5] };
					Out.RootPosDot[I] = Stage.Rot[I].Rotate(V);
					Out.RotDot[I] = QuatRate(Stage.Rot[I], W);
					break;
				}
				case EJointType::Ball:
					Out.RotDot[I] = QuatRate(Stage.Rot[I], { Stage.Qd[Off], Stage.Qd[Off + 1], Stage.Qd[Off + 2] });
					break;
				case EJointType::Revolute:
				case EJointType::Prismatic:
					Out.CoordDot[I] = Stage.Qd[Off];
					break;
				case EJointType::Prescribed:
					break;
				}
			}
		}

		/** Out = In + H * Rate; quaternions renormalised. Prescribed roots keep In's pose (PrepareStage moves them). */
		void Advance(const FMultibody& Model, const FMultibodyState& In, const FStateRate& Rate, double H, FMultibodyState& Out)
		{
			for (int I = 0; I < Model.NumBodies(); ++I)
			{
				const EJointType T = Model.Bodies[I].Joint;
				Out.RootPos[I] = In.RootPos[I] + Rate.RootPosDot[I] * H;
				Out.Rot[I] = HasQuat(T) ? QuatScaleAdd(In.Rot[I], Rate.RotDot[I], H).Normalized() : In.Rot[I];
				Out.Coord[I] = In.Coord[I] + Rate.CoordDot[I] * H;
				Out.RootVel[I] = In.RootVel[I];
				Out.RootAcc[I] = In.RootAcc[I];
			}
			for (int J = 0; J < Model.NumDof(); ++J)
			{
				Out.Qd[J] = In.Qd[J] + Rate.Qdd[J] * H;
			}
		}
	}

	void FRK4Work::Init(const FMultibody& Model)
	{
		const int N = Model.NumBodies();
		Scratch.Init(Model);
		Stage.Init(Model);
		for (FStateRate& R : K)
		{
			R.RootPosDot.assign(N, FVec3{});
			R.RotDot.assign(N, FQuatD{ 0, 0, 0, 0 });
			R.CoordDot.assign(N, 0.0);
			R.Qdd.assign(Model.NumDof(), 0.0);
		}
		Tau.assign(Model.NumDof(), 0.0);
		Fext.assign(N, FSVec{});
	}

	void IntegrateRK4(const FMultibody& Model, FMultibodyState& State, FRK4Work& Work, double Dt,
		const FVec3& Gravity, IMultibodyForces& Forces)
	{
		using namespace MultibodyDetail;
		const double W[4] = { 1.0 / 6.0, 2.0 / 6.0, 2.0 / 6.0, 1.0 / 6.0 };

		Work.Stage = State;
		EvalRate(Model, Work.Stage, Work, 0.0, W[0], Gravity, Forces, Work.K[0]);
		Advance(Model, State, Work.K[0], 0.5 * Dt, Work.Stage);
		EvalRate(Model, Work.Stage, Work, 0.5 * Dt, W[1], Gravity, Forces, Work.K[1]);
		Advance(Model, State, Work.K[1], 0.5 * Dt, Work.Stage);
		EvalRate(Model, Work.Stage, Work, 0.5 * Dt, W[2], Gravity, Forces, Work.K[2]);
		Advance(Model, State, Work.K[2], Dt, Work.Stage);
		EvalRate(Model, Work.Stage, Work, Dt, W[3], Gravity, Forces, Work.K[3]);

		// State += Dt/6 (K1 + 2 K2 + 2 K3 + K4), accumulated term by term.
		for (int Stage = 0; Stage < 4; ++Stage)
		{
			const double H = Dt * W[Stage];
			const FStateRate& K = Work.K[Stage];
			for (int I = 0; I < Model.NumBodies(); ++I)
			{
				State.RootPos[I] += K.RootPosDot[I] * H;
				if (HasQuat(Model.Bodies[I].Joint))
				{
					State.Rot[I] = QuatScaleAdd(State.Rot[I], K.RotDot[I], H);
				}
				State.Coord[I] += K.CoordDot[I] * H;
			}
			for (int J = 0; J < Model.NumDof(); ++J)
			{
				State.Qd[J] += K.Qdd[J] * H;
			}
		}
		for (int I = 0; I < Model.NumBodies(); ++I)
		{
			if (HasQuat(Model.Bodies[I].Joint))
			{
				State.Rot[I] = State.Rot[I].Normalized();
			}
		}
		Forces.PrepareStage(Dt, State);
	}

	void AddWorldForceAtPoint(const FBodyKinematics& K, const FVec3& ForceWorld, const FVec3& PointWorld, FSVec& FextBody)
	{
		const FMat3 Rt = K.Rot.Transposed();
		const FVec3 F = Rt * ForceWorld;
		const FVec3 P = Rt * (PointWorld - K.Pos);
		FextBody.A += Cross(P, F);
		FextBody.L += F;
	}

	void AddWorldTorque(const FBodyKinematics& K, const FVec3& TorqueWorld, FSVec& FextBody)
	{
		FextBody.A += K.Rot.Transposed() * TorqueWorld;
	}

	FMomentum ComputeMomentum(const FMultibody& Model, const FMultibodyScratch& Scratch, const FVec3& Gravity, int First, int Last)
	{
		if (Last < 0)
		{
			Last = Model.NumBodies();
		}
		FMomentum Out;
		for (int I = First; I < Last; ++I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			const FBodyKinematics& K = Scratch.Kin[I];
			const FVec3 ComW = WorldPoint(K, Def.Com);
			const FVec3 VComW = WorldPointVelocity(K, Def.Com);
			const FVec3 WW = K.Rot * K.Vel.A;
			const FMat3 IcW = K.Rot * Def.InertiaCom * K.Rot.Transposed();
			Out.Linear += VComW * Def.Mass;
			Out.AngularAboutOrigin += IcW * WW + Cross(ComW, VComW * Def.Mass);
			Out.Com += ComW * Def.Mass;
			Out.Mass += Def.Mass;
			Out.KineticEnergy += 0.5 * (Def.Mass * Dot(VComW, VComW) + Dot(WW, IcW * WW));
			Out.PotentialEnergy -= Def.Mass * Dot(Gravity, ComW);
		}
		Out.Com = Out.Com / Out.Mass;
		return Out;
	}

	FMat3 CompositeInertiaWorld(const FMultibody& Model, const FMultibodyScratch& Scratch, const FVec3& About, int First, int Last)
	{
		if (Last < 0)
		{
			Last = Model.NumBodies();
		}
		FMat3 Total;
		for (int I = First; I < Last; ++I)
		{
			const FBodyDef& Def = Model.Bodies[I];
			const FBodyKinematics& K = Scratch.Kin[I];
			const FVec3 ComW = WorldPoint(K, Def.Com);
			const FMat3 IcW = K.Rot * Def.InertiaCom * K.Rot.Transposed();
			Total = Total + IcW + PointMassInertia(Def.Mass, ComW - About);
		}
		return Total;
	}
}
