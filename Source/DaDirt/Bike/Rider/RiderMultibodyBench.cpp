// RiderMultibodyBench.cpp — the articulated-body solver checked against
// physics that has a closed-form answer, before any human is built on it.

#include "Bike/Common/BikeCommon.h"
#include "Bike/Rider/RiderMultibody.h"

#include <cmath>

namespace DaBike::Rider::MultibodyBench
{
	/** A uniform rod of mass M and length L along -z from its top end. */
	FBodyDef Rod(const char* Name, int Parent, EJointType Joint, const FVec3& JointPos, double Mass, double LengthM,
		double RadiusM = 0.01)
	{
		FBodyDef D;
		D.Name = Name;
		D.Parent = Parent;
		D.Joint = Joint;
		D.JointPosInParent = JointPos;
		D.Mass = Mass;
		D.Com = { 0, 0, -0.5 * LengthM };
		const double It = Mass * (LengthM * LengthM / 12.0 + RadiusM * RadiusM / 4.0);
		const double Il = Mass * RadiusM * RadiusM / 2.0;
		D.InertiaCom = FMat3::Diagonal(It, It, Il);
		return D;
	}

	/** No forces: the tree coasts (gravity is added by the integrator). */
	class FNoForces : public IMultibodyForces
	{
	public:
		void Forces(double, double, const FMultibodyState&, const FMultibodyScratch&, std::vector<double>&, std::vector<FSVec>&) override {}
	};

	/** Joint motors that circle the legs of a two-body "cat". */
	class FCatMotors : public IMultibodyForces
	{
	public:
		const FMultibody* Model = nullptr;
		double Time = 0.0;
		void Forces(double T, double, const FMultibodyState& S, const FMultibodyScratch&, std::vector<double>& Tau, std::vector<FSVec>&) override
		{
			// Swing the legs round a cone about the torso's axis: rate target (a cos wt, a sin wt, 0).
			const double Tn = Time + T;
			const int Off = Model->DofOffset(1);
			const double Want[3] = { 2.0 * std::cos(3.0 * Tn), 2.0 * std::sin(3.0 * Tn), 0.0 };
			for (int J = 0; J < 3; ++J)
			{
				Tau[Off + J] = 60.0 * (Want[J] - S.Qd[Off + J]);
			}
			Tau[Model->DofOffset(2)] = 30.0 * std::sin(6.0 * Tn);
		}
	};

	struct FChain
	{
		FMultibody Model;
		FMultibodyState State;
		FMultibodyScratch Scratch;
		FRK4Work Work;

		void Build()
		{
			Model.Finalize();
			State.Init(Model);
			Scratch.Init(Model);
			Work.Init(Model);
		}
		FMomentum Measure(const FVec3& G)
		{
			ForwardKinematics(Model, State, Scratch);
			return ComputeMomentum(Model, Scratch, G);
		}
	};

	void BuildTumbler(FChain& C)
	{
		C.Model.Bodies.push_back(Rod("a", -1, EJointType::Free, {}, 10.0, 0.5, 0.06));
		C.Model.Bodies.push_back(Rod("b", 0, EJointType::Ball, { 0, 0, -0.5 }, 4.0, 0.4, 0.04));
		C.Model.Bodies.push_back(Rod("c", 1, EJointType::Revolute, { 0, 0, -0.4 }, 2.0, 0.4, 0.03));
		C.Build();
		C.State.Qd[0] = 1.3; C.State.Qd[1] = -0.4; C.State.Qd[2] = 2.1;   // root spin
		C.State.Qd[6] = 3.0; C.State.Qd[7] = 1.0; C.State.Qd[9] = -5.0;  // joint rates
	}
}

DABIKE_BENCH(RiderMultibodySelfTest, "ridermb", "rider multibody solver: pendulum period, free fall, momentum and energy conservation")
{
	using namespace DaBike::Rider;
	using namespace DaBike::Rider::MultibodyBench;
	const double Dt = 1.0 / 960.0;   // the bike's fixed substep
	const FVec3 G{ 0, 0, -DaBike::KGravity };

	B.Section("compound pendulum: small-swing period against 2 pi sqrt(I / (m g d))");
	{
		FChain C;
		C.Model.Bodies.push_back(FBodyDef{ "base", -1, EJointType::Prescribed });
		C.Model.Bodies.push_back(Rod("rod", 0, EJointType::Revolute, {}, 2.0, 0.8, 0.0));
		C.Build();
		C.State.Coord[1] = 2.0 * DaBike::KDegToRad;
		FNoForces None;
		double T = 0.0, LastAngle = C.State.Coord[1], FirstCross = -1.0, LastCross = -1.0;
		int Crossings = 0;
		while (Crossings < 21 && T < 60.0)
		{
			IntegrateRK4(C.Model, C.State, C.Work, Dt, G, None);
			T += Dt;
			const double A = C.State.Coord[1];
			if ((A < 0.0) != (LastAngle < 0.0))
			{
				const double Tc = T - Dt * A / (A - LastAngle);
				if (FirstCross < 0.0)
				{
					FirstCross = Tc;
				}
				LastCross = Tc;
				++Crossings;
			}
			LastAngle = A;
		}
		const double Period = (LastCross - FirstCross) / 10.0;
		const double IPivot = 2.0 * 0.8 * 0.8 / 3.0;
		const double Linear = 2.0 * DaBike::KPi * std::sqrt(IPivot / (2.0 * DaBike::KGravity * 0.4));
		// Finite amplitude: T = T0 (1 + theta0^2 / 16 + ...)
		const double Theta0 = 2.0 * DaBike::KDegToRad;
		const double Analytic = Linear * (1.0 + Theta0 * Theta0 / 16.0);
		B.Printf("  period %.7f s, analytic %.7f s at 2 deg amplitude", Period, Analytic);
		B.Check("pendulum period error", (Period - Analytic) / Analytic * 100.0, -0.002, 0.002, "%",
			"compound pendulum with the theta^2/16 amplitude term");
	}

	B.Section("free tumbling three-link chain under gravity, 1 s at 960 Hz");
	{
		const double Steps = 960;
		FChain Euler, Rk;
		BuildTumbler(Euler);
		BuildTumbler(Rk);
		const FMomentum M0 = Rk.Measure(G);
		const double E0 = M0.KineticEnergy + M0.PotentialEnergy;
		FNoForces None;
		std::vector<double> Tau(Euler.Model.NumDof(), 0.0);
		std::vector<FSVec> Fext(Euler.Model.NumBodies(), FSVec{});
		double EulerEnergyDev = 0.0, RkEnergyDev = 0.0;
		for (int I = 0; I < Steps; ++I)
		{
			ForwardKinematics(Euler.Model, Euler.State, Euler.Scratch);
			ForwardDynamics(Euler.Model, Euler.State, Tau, Fext, G, Euler.Scratch);
			IntegrateSemiImplicit(Euler.Model, Euler.State, Euler.Scratch, Dt);
			IntegrateRK4(Rk.Model, Rk.State, Rk.Work, Dt, G, None);
			const FMomentum Me = Euler.Measure(G);
			const FMomentum Mr = Rk.Measure(G);
			EulerEnergyDev = std::fmax(EulerEnergyDev, std::fabs(Me.KineticEnergy + Me.PotentialEnergy - E0) / M0.KineticEnergy);
			RkEnergyDev = std::fmax(RkEnergyDev, std::fabs(Mr.KineticEnergy + Mr.PotentialEnergy - E0) / M0.KineticEnergy);
		}
		const FMomentum Me = Euler.Measure(G);
		const FMomentum Mr = Rk.Measure(G);
		const double Mass = Rk.Model.TotalMass();
		const auto Horizontal = [](const FVec3& A, const FVec3& Bv) { return std::hypot(A.X - Bv.X, A.Y - Bv.Y); };
		B.Printf("  semi-implicit Euler: CoM accel %.6f g, horizontal momentum error %.4f kg m/s, energy error %.2f %% of KE",
			-(Me.Linear.Z - M0.Linear.Z) / (Mass * DaBike::KGravity), Horizontal(Me.Linear, M0.Linear), EulerEnergyDev * 100.0);
		B.Printf("  RK4:                 CoM accel %.9f g, horizontal momentum error %.2e kg m/s, energy error %.2e %% of KE",
			-(Mr.Linear.Z - M0.Linear.Z) / (Mass * DaBike::KGravity), Horizontal(Mr.Linear, M0.Linear), RkEnergyDev * 100.0);
		B.Check("RK4 CoM acceleration / g", -(Mr.Linear.Z - M0.Linear.Z) / (Mass * DaBike::KGravity), 0.99999, 1.00001, "",
			"Newton: internal forces cancel");
		B.Check("RK4 horizontal momentum change", Horizontal(Mr.Linear, M0.Linear), 0.0, 1e-5, "kg m/s", "no horizontal force");
		B.Check("RK4 energy error", RkEnergyDev * 100.0, 0.0, 1e-3, "% of KE", "no dissipation in the model");
	}

	B.Section("prismatic joint: a free bead on a rod spun at constant rate, r = r0 cosh(w t)");
	{
		// The rod is a Prescribed root turning at w about z; the bead slides along
		// the rod's x with no friction. In the rod's frame only the centrifugal and
		// Coriolis terms act, and the radial solution is r0 cosh(w t) exactly.
		class FSpinRod : public IMultibodyForces
		{
		public:
			double Omega = 0.0;
			double Time = 0.0;
			void PrepareStage(double T, FMultibodyState& S) override
			{
				S.Rot[0] = FQuatD::AxisAngle({ 0, 0, 1 }, Omega * (Time + T));
				S.RootVel[0] = FSVec{ { 0, 0, Omega }, {} };
				S.RootAcc[0] = FSVec{};
			}
			void Forces(double, double, const FMultibodyState&, const FMultibodyScratch&, std::vector<double>&, std::vector<FSVec>&) override {}
		};
		FChain C;
		C.Model.Bodies.push_back(FBodyDef{ "rod", -1, EJointType::Prescribed });
		FBodyDef Bead;
		Bead.Name = "bead";
		Bead.Parent = 0;
		Bead.Joint = EJointType::Prismatic;
		Bead.Axis = { 1, 0, 0 };
		Bead.Mass = 0.1;
		Bead.InertiaCom = FMat3::Diagonal(1e-6, 1e-6, 1e-6);
		C.Model.Bodies.push_back(Bead);
		C.Build();
		const double R0 = 0.1, Omega = 2.0;
		C.State.Coord[1] = R0;
		FSpinRod Spin;
		Spin.Omega = Omega;
		for (int I = 0; I < 960; ++I)
		{
			Spin.Time = I * Dt;
			IntegrateRK4(C.Model, C.State, C.Work, Dt, {}, Spin);
		}
		const double Analytic = R0 * std::cosh(Omega * 1.0);
		B.Printf("  r(1 s) = %.9f m, analytic %.9f m", C.State.Coord[1], Analytic);
		B.Check("bead radius error", (C.State.Coord[1] - Analytic) / Analytic * 100.0, -1e-6, 1e-6, "%",
			"r'' = w^2 r in the rotating frame");
	}

	B.Section("a forest: two separate trees pushing on each other through a spring");
	{
		// Two free bodies (think bike and rider) joined only by a force element.
		// The spring force is evaluated at every RK4 stage on both trees, so the
		// pair keeps its momentum exactly.
		class FSpringBetween : public IMultibodyForces
		{
		public:
			void Forces(double, double, const FMultibodyState&, const FMultibodyScratch& Kin,
				std::vector<double>&, std::vector<FSVec>& Fext) override
			{
				const FVec3 PA = WorldPoint(Kin.Kin[0], { 0.3, 0.1, 0 });
				const FVec3 PB = WorldPoint(Kin.Kin[1], { -0.2, 0, 0.05 });
				const FVec3 VA = WorldPointVelocity(Kin.Kin[0], { 0.3, 0.1, 0 });
				const FVec3 VB = WorldPointVelocity(Kin.Kin[1], { -0.2, 0, 0.05 });
				// A contact force acts at ONE point on both bodies (here the midpoint);
				// applied at two different points, a pair of equal forces would be a torque.
				const FVec3 F = (PB - PA) * 20000.0 + (VB - VA) * 50.0;   // on A, towards B
				const FVec3 Mid = (PA + PB) * 0.5;
				AddWorldForceAtPoint(Kin.Kin[0], F, Mid, Fext[0]);
				AddWorldForceAtPoint(Kin.Kin[1], -F, Mid, Fext[1]);
			}
		};
		FChain C;
		C.Model.Bodies.push_back(Rod("bike", -1, EJointType::Free, {}, 107.0, 1.4, 0.3));
		C.Model.Bodies.push_back(Rod("rider", -1, EJointType::Free, {}, 85.0, 1.7, 0.2));
		C.Build();
		C.State.RootPos[1] = { 0.6, 0.15, 0.1 };
		C.State.Qd[0] = 0.5; C.State.Qd[5] = 1.0;     // bike tumbling and rising
		C.State.Qd[6 + 2] = -2.0; C.State.Qd[6 + 3] = 3.0;
		const FMomentum M0 = C.Measure({});
		FSpringBetween Spring;
		double LMax = 0.0, PMax = 0.0;
		for (int I = 0; I < 960; ++I)
		{
			IntegrateRK4(C.Model, C.State, C.Work, Dt, {}, Spring);
			const FMomentum M = C.Measure({});
			LMax = std::fmax(LMax, Length(M.AngularAboutOrigin - M0.AngularAboutOrigin));
			PMax = std::fmax(PMax, Length(M.Linear - M0.Linear));
		}
		B.Check("forest: peak linear momentum error", PMax, 0.0, 1e-6, "kg m/s", "equal and opposite at every stage");
		B.Check("forest: peak angular momentum error", LMax, 0.0, 1e-6, "kg m^2/s", "same lines of action");
	}

	B.Section("zero gravity, joint motors only: the falling-cat turn");
	{
		FChain C;
		C.Model.Bodies.push_back(Rod("torso", -1, EJointType::Free, {}, 40.0, 0.6, 0.15));
		C.Model.Bodies.push_back(Rod("legs", 0, EJointType::Ball, { 0, 0, -0.6 }, 30.0, 0.9, 0.12));
		C.Model.Bodies.push_back(Rod("arm", 0, EJointType::Revolute, { 0, 0.2, 0.0 }, 4.0, 0.6, 0.04));
		C.Build();
		C.State.Rot[1] = FQuatD::AxisAngle({ 0, 1, 0 }, 0.6);
		const FMomentum M0 = C.Measure({});
		const FQuatD Rot0 = C.State.Rot[0];
		FCatMotors Motors;
		Motors.Model = &C.Model;
		double LMax = 0.0, PMax = 0.0;
		for (int I = 0; I < 2 * 960; ++I)
		{
			Motors.Time = I * Dt;
			IntegrateRK4(C.Model, C.State, C.Work, Dt, {}, Motors);
			const FMomentum M = C.Measure({});
			LMax = std::fmax(LMax, Length(M.AngularAboutOrigin - M0.AngularAboutOrigin));
			PMax = std::fmax(PMax, Length(M.Linear - M0.Linear));
		}
		const double Turned = Length((C.State.Rot[0] * Rot0.Conjugate()).ToRotationVector());
		B.Printf("  torso reoriented by %.1f deg while angular momentum stayed zero", Turned / DaBike::KDegToRad);
		B.Check("peak linear momentum error", PMax, 0.0, 1e-6, "kg m/s", "internal forces cancel");
		B.Check("peak angular momentum error", LMax, 0.0, 1e-5, "kg m^2/s", "internal torques cancel");
		B.Check("reorientation at zero momentum", Turned / DaBike::KDegToRad, 5.0, 360.0, "deg",
			"a jointed body can turn itself with no angular momentum (Kane & Scher 1969, falling cat)");
	}
}
