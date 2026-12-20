// ShimStack.cpp — annular plate theory, the stack's contact problem, the lift table.
// See ShimStack.h and docs/bike/Suspension.md section 4.

#include "Bike/Suspension/ShimStack.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension::ShimStackDetail
{
	/** Trapezoid intervals across one plate. Numerical, not physical: the shimstack
	 *  bench shows N and 2N agree to better than 1e-5 and the closed form to 1e-4. */
	constexpr int KPlateIntervals = 1600;

	/** Interior rings (besides the shims' own edges) where two shims may press on
	 *  each other. Numerical: with 0 the stack touches only at edges (the leaf-spring
	 *  idealisation); the bench shows the lift changes by < 1 % going from 6 to 12. */
	constexpr int KInteriorContactRings = 6;

	/** Points on the pressure ladder the lift table is built on. Numerical. */
	constexpr int KTablePoints = 320;

	/** The ladder's top. Fork base valves reach ~10 MPa at 5 m/s; beyond the top the
	 *  table extends linearly, which is exact for linear plate theory once every
	 *  contact has closed. */
	constexpr double KTableMaxPressurePa = 40.0e6;

	/** g(r) = int_r^a L(s) / (D s) ds, with L(s) = int_s^a q(t) t dt, in closed form. */
	double LoadPotential(const FPlateLoad& Load, double R, double ClampR, double OuterR, double D)
	{
		if (Load.bRing)
		{
			const double Rho = Load.R1;
			if (Rho <= ClampR || Rho > OuterR * (1.0 + 1.0e-12) || R >= Rho)
			{
				return 0.0;
			}
			return Load.Magnitude / (2.0 * KPi * D) * std::log(Rho / R);
		}
		const double R1 = Clamp(Load.R1, ClampR, OuterR);
		const double R2 = Clamp(Load.R2, ClampR, OuterR);
		if (R2 <= R1 || R >= R2)
		{
			return 0.0;
		}
		const double P = Load.Magnitude;
		if (R < R1)
		{
			return P / (2.0 * D) * ((R2 * R2 - R1 * R1) * std::log(R1 / R) + R2 * R2 * std::log(R2 / R1) - 0.5 * (R2 * R2 - R1 * R1));
		}
		return P / (2.0 * D) * (R2 * R2 * std::log(R2 / R) - 0.5 * (R2 * R2 - R * R));
	}

	/** Dense solve A x = b, Gaussian elimination with partial pivoting. A is n x n row-major
	 *  and is destroyed. Returns false if singular. */
	bool SolveDense(std::vector<double>& A, std::vector<double>& B, int N)
	{
		for (int Col = 0; Col < N; ++Col)
		{
			int Pivot = Col;
			double Best = std::fabs(A[Col * N + Col]);
			for (int Row = Col + 1; Row < N; ++Row)
			{
				const double V = std::fabs(A[Row * N + Col]);
				if (V > Best)
				{
					Best = V;
					Pivot = Row;
				}
			}
			if (!(Best > 0.0))
			{
				return false;
			}
			if (Pivot != Col)
			{
				for (int K = 0; K < N; ++K)
				{
					std::swap(A[Col * N + K], A[Pivot * N + K]);
				}
				std::swap(B[Col], B[Pivot]);
			}
			const double Inv = 1.0 / A[Col * N + Col];
			for (int Row = Col + 1; Row < N; ++Row)
			{
				const double F = A[Row * N + Col] * Inv;
				if (F == 0.0)
				{
					continue;
				}
				for (int K = Col; K < N; ++K)
				{
					A[Row * N + K] -= F * A[Col * N + K];
				}
				B[Row] -= F * B[Col];
			}
		}
		for (int Row = N - 1; Row >= 0; --Row)
		{
			double S = B[Row];
			for (int K = Row + 1; K < N; ++K)
			{
				S -= A[Row * N + K] * B[K];
			}
			B[Row] = S / A[Row * N + Row];
		}
		return true;
	}

	/** The linear complementarity problem  g = Q + M z >= 0, z >= 0, z.g = 0  by an
	 *  active-set method (warm-started from Active), falling back to projected
	 *  Gauss-Seidel. M is a symmetric positive compliance matrix, n small. */
	void SolveContactLcp(const std::vector<double>& Q, const std::vector<double>& M, int N,
		std::vector<char>& Active, std::vector<double>& Z)
	{
		Z.assign(N, 0.0);
		double Scale = 0.0;
		for (int I = 0; I < N; ++I)
		{
			Scale = std::max(Scale, M[I * N + I]);
		}
		const double GapTol = 1.0e-15;                     // m: far below any shim lift
		const double ForceTol = GapTol / std::max(Scale, 1.0e-30);
		std::vector<int> Idx;
		std::vector<double> A, B;
		bool bDone = false;
		for (int Iter = 0; Iter < 6 * N + 20 && !bDone; ++Iter)
		{
			Idx.clear();
			for (int I = 0; I < N; ++I)
			{
				if (Active[I])
				{
					Idx.push_back(I);
				}
			}
			const int K = static_cast<int>(Idx.size());
			Z.assign(N, 0.0);
			if (K > 0)
			{
				A.assign(static_cast<size_t>(K) * K, 0.0);
				B.assign(K, 0.0);
				for (int R = 0; R < K; ++R)
				{
					for (int C = 0; C < K; ++C)
					{
						A[R * K + C] = M[Idx[R] * N + Idx[C]];
					}
					B[R] = -Q[Idx[R]];
				}
				if (!SolveDense(A, B, K))
				{
					break;
				}
				int Worst = -1;
				double WorstZ = -ForceTol;
				for (int R = 0; R < K; ++R)
				{
					if (B[R] < WorstZ)
					{
						WorstZ = B[R];
						Worst = Idx[R];
					}
				}
				if (Worst >= 0)
				{
					Active[Worst] = 0;
					continue;
				}
				for (int R = 0; R < K; ++R)
				{
					Z[Idx[R]] = B[R];
				}
			}
			int Worst = -1;
			double WorstGap = -GapTol;
			for (int I = 0; I < N; ++I)
			{
				if (Active[I])
				{
					continue;
				}
				double G = Q[I];
				for (int J = 0; J < N; ++J)
				{
					G += M[I * N + J] * Z[J];
				}
				if (G < WorstGap)
				{
					WorstGap = G;
					Worst = I;
				}
			}
			if (Worst < 0)
			{
				bDone = true;
			}
			else
			{
				Active[Worst] = 1;
			}
		}
		if (bDone)
		{
			return;
		}
		// Fallback: projected Gauss-Seidel from zero; converges for a symmetric positive M.
		Z.assign(N, 0.0);
		for (int Sweep = 0; Sweep < 200000; ++Sweep)
		{
			double Change = 0.0;
			for (int I = 0; I < N; ++I)
			{
				double G = Q[I];
				for (int J = 0; J < N; ++J)
				{
					G += M[I * N + J] * Z[J];
				}
				const double NewZ = std::max(0.0, Z[I] - G / M[I * N + I]);
				Change = std::max(Change, std::fabs(NewZ - Z[I]));
				Z[I] = NewZ;
			}
			if (Change < ForceTol)
			{
				break;
			}
		}
		for (int I = 0; I < N; ++I)
		{
			Active[I] = Z[I] > 0.0 ? 1 : 0;
		}
	}
}

namespace DaBike::Suspension
{
	void AnnularPlateResponse(double ClampR, double OuterR, double FlexRigidity, double Poisson,
		const FPlateLoad& Load, const std::vector<double>& QueryR, std::vector<double>& OutW, double& OutClampCurvature)
	{
		using namespace ShimStackDetail;
		const double B = ClampR;
		const double A = OuterR;
		const int N = KPlateIntervals;
		const double H = (A - B) / N;
		std::vector<double> G(N + 1), W(N + 1), Theta(N + 1);
		// G(r) = int_b^r s g(s) ds
		G[0] = 0.0;
		double PrevRG = B * LoadPotential(Load, B, B, A, FlexRigidity);
		for (int I = 1; I <= N; ++I)
		{
			const double R = B + I * H;
			const double RG = R * LoadPotential(Load, R, B, A, FlexRigidity);
			G[I] = G[I - 1] + 0.5 * H * (PrevRG + RG);
			PrevRG = RG;
		}
		// Free outer edge: radial moment zero, psi(a) = (1 - nu) theta(a) / a.
		const double Denominator = 1.0 - (1.0 - Poisson) * (A * A - B * B) / (2.0 * A * A);
		const double PsiA = (1.0 - Poisson) * G[N] / (A * A) / Denominator;
		Theta[0] = 0.0;                                   // clamped: no slope
		W[0] = 0.0;                                       // clamped: no deflection
		for (int I = 1; I <= N; ++I)
		{
			const double R = B + I * H;
			Theta[I] = (0.5 * PsiA * (R * R - B * B) + G[I]) / R;
			W[I] = W[I - 1] + 0.5 * H * (Theta[I - 1] + Theta[I]);
		}
		OutClampCurvature = PsiA + LoadPotential(Load, B, B, A, FlexRigidity);
		OutW.assign(QueryR.size(), 0.0);
		for (size_t Q = 0; Q < QueryR.size(); ++Q)
		{
			const double R = Clamp(QueryR[Q], B, A);
			const double U = (R - B) / H;
			const int I0 = std::min(N - 1, static_cast<int>(U));
			const double T = U - I0;
			OutW[Q] = W[I0] + T * (W[I0 + 1] - W[I0]);
		}
	}

	void FShimStack::Derive()
	{
		using namespace ShimStackDetail;
		bValid = false;
		Groups.clear();
		Contacts.clear();
		TablePressurePa.clear();
		TableLiftM.clear();
		TableStressPa.clear();
		const double ClampR = 0.5 * Spec.ClampDiameterM;
		const double SeatR = 0.5 * Spec.SeatDiameterM;
		if (Spec.Shims.empty() || !(ClampR > 0.0) || !(SeatR > ClampR) || 0.5 * Spec.Shims[0].DiameterM < SeatR)
		{
			return;
		}

		// Groups: consecutive shims of one diameter bend as one plate (D adds; see header).
		const double PlateFactor = Spec.YoungPa / (12.0 * (1.0 - Square(Spec.Poisson)));
		for (const FShim& S : Spec.Shims)
		{
			const double R = 0.5 * S.DiameterM;
			const double D = PlateFactor * S.ThicknessM * S.ThicknessM * S.ThicknessM;
			if (!Groups.empty() && std::fabs(Groups.back().OuterRadiusM - R) < 1.0e-9)
			{
				Groups.back().FlexRigidityNm += D;
				Groups.back().ThicknessM += S.ThicknessM;
				Groups.back().ThickestM = std::max(Groups.back().ThickestM, S.ThicknessM);
			}
			else
			{
				FShimGroup G;
				G.OuterRadiusM = R;
				G.FlexRigidityNm = D;
				G.ThicknessM = S.ThicknessM;
				G.ThickestM = S.ThicknessM;
				Groups.push_back(G);
			}
		}
		const int NumGroups = static_cast<int>(Groups.size());
		const auto Exists = [&](int G, double R) { return Groups[G].OuterRadiusM >= R * (1.0 - 1.0e-9) && Groups[G].OuterRadiusM > ClampR; };

		// Rings where shims may touch: every shim edge, plus interior rings.
		std::vector<double> Rings;
		double MaxR = ClampR;
		for (const FShimGroup& G : Groups)
		{
			if (G.OuterRadiusM > ClampR)
			{
				Rings.push_back(G.OuterRadiusM);
				MaxR = std::max(MaxR, G.OuterRadiusM);
			}
		}
		for (int I = 1; I <= KInteriorContactRings; ++I)
		{
			Rings.push_back(ClampR + (MaxR - ClampR) * I / (KInteriorContactRings + 1.0));
		}
		std::sort(Rings.begin(), Rings.end());
		std::vector<double> Unique;
		const double MinSpacing = 0.02 * (MaxR - ClampR);
		for (double R : Rings)
		{
			// Keep shim edges exact: an interior ring too close to an edge is dropped, not the edge.
			bool bEdge = false;
			for (const FShimGroup& G : Groups)
			{
				bEdge = bEdge || std::fabs(G.OuterRadiusM - R) < 1.0e-12;
			}
			if (!Unique.empty() && R - Unique.back() < MinSpacing)
			{
				if (bEdge)
				{
					Unique.back() = R;
				}
				continue;
			}
			Unique.push_back(R);
		}
		for (double R : Unique)
		{
			int Prev = -1;
			for (int G = 0; G < NumGroups; ++G)
			{
				if (!Exists(G, R))
				{
					continue;
				}
				if (Prev >= 0)
				{
					FShimContact C;
					C.Front = Prev;
					C.Back = G;
					C.RadiusM = R;
					for (int Mid = Prev + 1; Mid < G; ++Mid)
					{
						C.InitialGapM += Groups[Mid].ThicknessM;   // smaller shims (or spacers) between them
					}
					Contacts.push_back(C);
				}
				Prev = G;
			}
		}

		// Constraints: every contact, then the seat. Unknowns: their ring forces.
		const int NumContacts = static_cast<int>(Contacts.size());
		NumConstraints = NumContacts + 1;
		const int N = NumConstraints;
		std::vector<double> ConstraintR(N);
		for (int I = 0; I < NumContacts; ++I)
		{
			ConstraintR[I] = Contacts[I].RadiusM;
		}
		ConstraintR[N - 1] = SeatR;
		// Coefficient of group G's deflection at constraint I in that constraint's gap.
		const auto GapCoeff = [&](int I, int G) -> double
		{
			if (I == N - 1)
			{
				return G == 0 ? 1.0 : 0.0;                 // seat gap = w0(seat) - offset
			}
			const FShimContact& C = Contacts[I];
			return (G == C.Back ? 1.0 : 0.0) - (G == C.Front ? 1.0 : 0.0);
		};

		Q0.assign(N, 0.0);
		QP.assign(N, 0.0);
		M.assign(static_cast<size_t>(N) * N, 0.0);
		Kappa0.assign(NumGroups, 0.0);
		KappaP.assign(NumGroups, 0.0);
		KappaZ.assign(static_cast<size_t>(NumGroups) * N, 0.0);
		for (int I = 0; I < NumContacts; ++I)
		{
			Q0[I] = Contacts[I].InitialGapM;
		}
		Q0[N - 1] = -Spec.SeatOffsetM;

		std::vector<double> W;
		double Kappa = 0.0;
		// Unit pressure on the face group, over the port windows.
		{
			FPlateLoad P;
			P.bRing = false;
			P.R1 = 0.5 * Spec.PortInnerDiameterM;
			P.R2 = SeatR;
			P.Magnitude = Spec.WindowFraction;
			AnnularPlateResponse(ClampR, Groups[0].OuterRadiusM, Groups[0].FlexRigidityNm, Spec.Poisson, P, ConstraintR, W, Kappa);
			for (int I = 0; I < N; ++I)
			{
				QP[I] = GapCoeff(I, 0) * (ConstraintR[I] <= Groups[0].OuterRadiusM * (1.0 + 1.0e-12) ? W[I] : 0.0);
			}
			KappaP[0] = Kappa;
		}
		// Unit ring force of each unknown on the groups it acts on.
		for (int J = 0; J < N; ++J)
		{
			int LoadGroups[2] = { 0, -1 };
			double LoadSigns[2] = { 1.0, 0.0 };
			if (J < NumContacts)
			{
				LoadGroups[0] = Contacts[J].Back;
				LoadSigns[0] = 1.0;                         // pushed away from the piston
				LoadGroups[1] = Contacts[J].Front;
				LoadSigns[1] = -1.0;                        // pushed back toward it
			}
			for (int L = 0; L < 2; ++L)
			{
				const int G = LoadGroups[L];
				if (G < 0)
				{
					continue;
				}
				FPlateLoad Ring;
				Ring.bRing = true;
				Ring.R1 = ConstraintR[J];
				Ring.Magnitude = LoadSigns[L];
				AnnularPlateResponse(ClampR, Groups[G].OuterRadiusM, Groups[G].FlexRigidityNm, Spec.Poisson, Ring, ConstraintR, W, Kappa);
				for (int I = 0; I < N; ++I)
				{
					const double Coeff = GapCoeff(I, G);
					if (Coeff != 0.0 && ConstraintR[I] <= Groups[G].OuterRadiusM * (1.0 + 1.0e-12))
					{
						M[static_cast<size_t>(I) * N + J] += Coeff * W[I];
					}
				}
				KappaZ[static_cast<size_t>(G) * N + J] += Kappa;
			}
		}
		bValid = true;

		// Crack pressure: where the seat stops pushing (the seat force falls linearly in pieces).
		CrackPressurePa = 0.0;
		if (Solve(0.0).SeatForceN > 0.0)
		{
			double Hi = 1.0e3;
			while (Solve(Hi).SeatForceN > 0.0 && Hi < 1.0e9)
			{
				Hi *= 2.0;
			}
			CrackPressurePa = SolveBisect([this](double P) { return Solve(P).SeatForceN > 0.0 ? 1.0 : -1.0; }, 0.0, Hi, 1.0e-6);
		}

		// The lift table on a quadratic ladder, with the crack pressure as an exact node.
		TableMaxPressurePa = std::max(KTableMaxPressurePa, 4.0 * CrackPressurePa);
		std::vector<double> Ladder;
		for (int I = 0; I <= KTablePoints; ++I)
		{
			Ladder.push_back(TableMaxPressurePa * Square(static_cast<double>(I) / KTablePoints));
		}
		Ladder.push_back(CrackPressurePa);
		std::sort(Ladder.begin(), Ladder.end());
		for (double P : Ladder)
		{
			if (!TablePressurePa.empty() && P - TablePressurePa.back() < 1.0e-9)
			{
				continue;
			}
			const FShimStackSolution S = Solve(P);
			TablePressurePa.push_back(P);
			TableLiftM.push_back(S.LiftM);
			TableStressPa.push_back(S.MaxClampStressPa);
		}
		const double Dp = std::max(1.0e3, 0.01 * CrackPressurePa);
		const double L1 = Solve(CrackPressurePa + Dp).LiftM;
		const double L2 = Solve(CrackPressurePa + 2.0 * Dp).LiftM;
		InitialStiffnessPaPerM = L2 > L1 ? Dp / (L2 - L1) : 0.0;
	}

	FShimStackSolution FShimStack::Solve(double PressurePa) const
	{
		using namespace ShimStackDetail;
		FShimStackSolution Out;
		Out.PressurePa = PressurePa;
		if (!bValid)
		{
			return Out;
		}
		const int N = NumConstraints;
		std::vector<double> Q(N);
		for (int I = 0; I < N; ++I)
		{
			Q[I] = Q0[I] + PressurePa * QP[I];
		}
		std::vector<char> Active(N, 1);
		std::vector<double> Z;
		SolveContactLcp(Q, M, N, Active, Z);
		double SeatGap = Q[N - 1];
		for (int J = 0; J < N; ++J)
		{
			SeatGap += M[static_cast<size_t>(N - 1) * N + J] * Z[J];
		}
		Out.LiftM = std::max(0.0, SeatGap);
		Out.SeatForceN = Z[N - 1];
		for (int J = 0; J < N - 1; ++J)
		{
			Out.ActiveContacts += Z[J] > 0.0 ? 1 : 0;
		}
		for (size_t G = 0; G < Groups.size(); ++G)
		{
			double K = Kappa0[G] + PressurePa * KappaP[G];
			for (int J = 0; J < N; ++J)
			{
				K += KappaZ[G * N + J] * Z[J];
			}
			// sigma = E (t/2) kappa / (1 - nu^2) in the thickest shim of the group.
			const double Stress = Spec.YoungPa * 0.5 * Groups[G].ThickestM * std::fabs(K) / (1.0 - Square(Spec.Poisson));
			Out.MaxClampStressPa = std::max(Out.MaxClampStressPa, Stress);
		}
		return Out;
	}

	namespace ShimStackDetail
	{
		double TableLookup(const std::vector<double>& X, const std::vector<double>& Y, double At)
		{
			const size_t N = X.size();
			if (N == 0)
			{
				return 0.0;
			}
			if (At <= X[0])
			{
				return Y[0];
			}
			if (At >= X[N - 1])
			{
				// Linear beyond the end (linear plate theory with every contact closed).
				const double Slope = (Y[N - 1] - Y[N - 2]) / (X[N - 1] - X[N - 2]);
				return Y[N - 1] + Slope * (At - X[N - 1]);
			}
			const size_t Hi = static_cast<size_t>(std::upper_bound(X.begin(), X.end(), At) - X.begin());
			const double T = (At - X[Hi - 1]) / (X[Hi] - X[Hi - 1]);
			return Y[Hi - 1] + T * (Y[Hi] - Y[Hi - 1]);
		}
	}

	double FShimStack::LiftAt(double PressurePa) const
	{
		// The table holds zero lift up to the crack pressure, which is one of its nodes.
		if (!bValid || PressurePa <= CrackPressurePa)
		{
			return bValid && CrackPressurePa <= 0.0 ? std::max(0.0, ShimStackDetail::TableLookup(TablePressurePa, TableLiftM, std::max(0.0, PressurePa))) : 0.0;
		}
		return std::max(0.0, ShimStackDetail::TableLookup(TablePressurePa, TableLiftM, PressurePa));
	}

	double FShimStack::ClampStressAt(double PressurePa) const
	{
		return bValid ? ShimStackDetail::TableLookup(TablePressurePa, TableStressPa, std::max(0.0, PressurePa)) : 0.0;
	}
}

// ---------------------------------------------------------------------------
// Bench: plate theory against its closed form, then the stack rules tuners use.
// ---------------------------------------------------------------------------

namespace DaBike::Suspension::ShimStackBench
{
	/** Closed form (Kirchhoff, w = C1 + C2 r^2 + C3 ln r + C4 r^2 ln r) for an annular
	 *  plate clamped at b, free at a, with a ring force F at its free edge: the
	 *  independent check on the numerical integration. Returns w(a). */
	double ClosedFormEdgeRing(double B, double A, double D, double Nu, double F)
	{
		const double C4 = -F / (8.0 * KPi * D);
		// w'(b) = 0:            2 b C2 + C3 / b = -C4 (2 b ln b + b)
		// Mr(a) = 0: 2 (1 + nu) C2 + (nu - 1) C3 / a^2 = -C4 ((3 + nu) + 2 (1 + nu) ln a)
		const double A11 = 2.0 * B;
		const double A12 = 1.0 / B;
		const double B1 = -C4 * (2.0 * B * std::log(B) + B);
		const double A21 = 2.0 * (1.0 + Nu);
		const double A22 = (Nu - 1.0) / (A * A);
		const double B2 = -C4 * ((3.0 + Nu) + 2.0 * (1.0 + Nu) * std::log(A));
		const double Det = A11 * A22 - A12 * A21;
		const double C2 = (B1 * A22 - A12 * B2) / Det;
		const double C3 = (A11 * B2 - B1 * A21) / Det;
		const double C1 = -(C2 * B * B + C3 * std::log(B) + C4 * B * B * std::log(B));
		return C1 + C2 * A * A + C3 * std::log(A) + C4 * A * A * std::log(A);
	}

	FShimStackSpec BaseSpec()
	{
		// A 50 mm shock piston face: clamp 22 mm, ports from 26 mm to a 42 mm seat (illustrative).
		FShimStackSpec S;
		S.ClampDiameterM = 22.0 * KMmToM;
		S.SeatDiameterM = 42.0 * KMmToM;
		S.PortInnerDiameterM = 30.0 * KMmToM;
		S.WindowFraction = 0.6;
		S.SeatLandWidthM = 1.0 * KMmToM;
		return S;
	}
}

DABIKE_BENCH(SuspShimStack, "shimstack", "shim plate theory vs closed form; stack stiffness, crossover, preload")
{
	using namespace DaBike;
	using namespace DaBike::Suspension;
	using namespace DaBike::Suspension::ShimStackBench;

	B.Section("one annular plate: numerical integration vs the closed form");
	{
		const double Bc = 11.0e-3, Ac = 22.0e-3, T = 0.2e-3;
		const double D = KShimYoungPa * T * T * T / (12.0 * (1.0 - Square(KShimPoisson)));
		std::vector<double> Q = { Ac };
		std::vector<double> W;
		double K = 0.0;
		FPlateLoad Ring;
		Ring.R1 = Ac;
		Ring.Magnitude = 10.0;
		AnnularPlateResponse(Bc, Ac, D, KShimPoisson, Ring, Q, W, K);
		const double Exact = ClosedFormEdgeRing(Bc, Ac, D, KShimPoisson, 10.0);
		B.Printf("  22/44 mm x 0.20 mm shim, 10 N on its edge: numerical %.6f mm, closed form %.6f mm", W[0] * 1e3, Exact * 1e3);
		B.Check("plate solver vs Kirchhoff closed form", W[0] / Exact, 0.9999, 1.0001, "", "same plate, w = C1 + C2 r^2 + C3 ln r + C4 r^2 ln r");

		// Narrow ring: a cantilever strip, delta = (F / 2 pi a) L^3 / (3 D).
		const double Bn = 20.0e-3, An = 20.2e-3;
		Q = { An };
		Ring.R1 = An;
		AnnularPlateResponse(Bn, An, D, KShimPoisson, Ring, Q, W, K);
		const double Beam = (10.0 / (2.0 * KPi * An)) * std::pow(An - Bn, 3) / (3.0 * D);
		B.Check("narrow annulus vs cantilever strip", W[0] / Beam, 0.98, 1.02, "", "plate in cylindrical bending, L/b = 1 %");

		// Reciprocity (Maxwell-Betti): w(r1 | ring at r2) = w(r2 | ring at r1).
		std::vector<double> Q2 = { 15.0e-3, 20.0e-3 };
		Ring.R1 = 20.0e-3;
		Ring.Magnitude = 1.0;
		AnnularPlateResponse(Bc, Ac, D, KShimPoisson, Ring, Q2, W, K);
		const double W12 = W[0];
		Ring.R1 = 15.0e-3;
		AnnularPlateResponse(Bc, Ac, D, KShimPoisson, Ring, Q2, W, K);
		B.Check("reciprocity w(15|20) / w(20|15)", W12 / W[1], 0.99999, 1.00001, "", "Maxwell-Betti");

		// A pressure band equals the sum of the rings it is made of.
		FPlateLoad Band;
		Band.bRing = false;
		Band.R1 = 15.0e-3;
		Band.R2 = 21.0e-3;
		Band.Magnitude = 1.0e6;
		Q = { Ac };
		AnnularPlateResponse(Bc, Ac, D, KShimPoisson, Band, Q, W, K);
		const double WBand = W[0];
		double WRings = 0.0;
		const int Slices = 400;
		for (int I = 0; I < Slices; ++I)
		{
			const double R = Band.R1 + (I + 0.5) * (Band.R2 - Band.R1) / Slices;
			Ring.R1 = R;
			Ring.Magnitude = Band.Magnitude * 2.0 * KPi * R * (Band.R2 - Band.R1) / Slices;
			AnnularPlateResponse(Bc, Ac, D, KShimPoisson, Ring, Q, W, K);
			WRings += W[0];
		}
		B.Check("pressure band vs 400 rings", WBand / WRings, 0.9999, 1.0001, "", "superposition");
	}

	B.Section("stack rules");
	{
		FShimStackSpec S1 = BaseSpec();
		S1.Shims = { { 44e-3, 0.10e-3 } };
		FShimStack One;
		One.Spec = S1;
		One.Derive();
		FShimStackSpec S2 = BaseSpec();
		S2.Shims = { { 44e-3, 0.10e-3 }, { 44e-3, 0.10e-3 } };
		FShimStack Two;
		Two.Spec = S2;
		Two.Derive();
		FShimStackSpec S3 = BaseSpec();
		S3.Shims = { { 44e-3, 0.20e-3 } };
		FShimStack Thick;
		Thick.Spec = S3;
		Thick.Derive();
		const double P = 0.5e6;
		const double L1 = One.LiftAt(P), L2 = Two.LiftAt(P), L3 = Thick.LiftAt(P);
		B.Printf("  at 0.5 MPa: 1 x 0.10 lifts %.4f mm, 2 x 0.10 %.4f mm, 1 x 0.20 %.4f mm", L1 * 1e3, L2 * 1e3, L3 * 1e3);
		B.Check("two 0.10 shims vs one: stiffness x 2", L1 / L2, 1.999, 2.001, "", "free-stacked shims: D adds (sum t^3)");
		B.Check("one 0.20 vs one 0.10: stiffness x 8", L1 / L3, 7.99, 8.01, "", "D ~ t^3 (Restackor: 0.2 mm = 8 x 0.1 mm)");

		// The discrete contact rings: a back shim 0.01 mm smaller than the face shim must
		// behave almost exactly like an equal one (they bend together).
		FShimStackSpec S4 = BaseSpec();
		S4.Shims = { { 44e-3, 0.10e-3 }, { 43.99e-3, 0.10e-3 } };
		FShimStack Near;
		Near.Spec = S4;
		Near.Derive();
		B.Check("44 + 43.99 vs 44 + 44 (contact rings)", Near.LiftAt(P) / L2, 0.97, 1.03, "", "nearly equal shims bend as one");

		// A taper: each smaller shim adds less.
		FShimStackSpec S5 = BaseSpec();
		S5.Shims = { { 44e-3, 0.15e-3 }, { 42e-3, 0.15e-3 }, { 40e-3, 0.15e-3 }, { 38e-3, 0.15e-3 }, { 36e-3, 0.15e-3 } };
		FShimStack Taper;
		Taper.Spec = S5;
		Taper.Derive();
		FShimStackSpec S6 = BaseSpec();
		S6.Shims = { { 44e-3, 0.15e-3 } };
		FShimStack Face;
		Face.Spec = S6;
		Face.Derive();
		const double Ratio = Face.LiftAt(P) / Taper.LiftAt(P);
		B.Printf("  taper 44/42/40/38/36 x 0.15 is %.2f x as stiff as the 44 alone (5 equal would be 5.00)", Ratio);
		B.Check("taper stiffening", Ratio, 1.5, 5.0, "", "between one shim and five equal shims");
		B.Printf("  taper clamp stress at 0.5 MPa: %.0f MPa", Taper.ClampStressAt(P) * 1e-6);
	}

	B.Section("crossover: two-stage stack");
	{
		FShimStackSpec S = BaseSpec();
		S.Shims = { { 44e-3, 0.10e-3 }, { 44e-3, 0.10e-3 }, { 30e-3, 0.10e-3 }, { 42e-3, 0.20e-3 }, { 38e-3, 0.20e-3 }, { 34e-3, 0.20e-3 } };
		FShimStack X;
		X.Spec = S;
		X.Derive();
		B.Printf("  face 2 x 44x0.10, crossover 30x0.10, then 42/38/34 x 0.20");
		B.Printf("  %10s %10s %14s %10s", "p kPa", "lift mm", "dp/dlift GPa/m", "contacts");
		double PrevP = 0.0, PrevL = 0.0, FirstSlope = 0.0, LastSlope = 0.0;
		for (int I = 1; I <= 16; ++I)
		{
			const double P = 2.0e3 * I;
			const FShimStackSolution Sol = X.Solve(P);
			const double Slope = (P - PrevP) / std::max(1e-15, Sol.LiftM - PrevL);
			if (I == 1)
			{
				FirstSlope = Slope;
			}
			LastSlope = Slope;
			B.Printf("  %10.1f %10.4f %14.4g %10d", P * 1e-3, Sol.LiftM * 1e3, Slope * 1e-9, Sol.ActiveContacts);
			PrevP = P;
			PrevL = Sol.LiftM;
		}
		B.Check("crossover stiffens the stack once the gap closes", LastSlope / FirstSlope, 2.0, 1.0e3, "", "two-stage: face alone, then face + high-speed stack");
	}

	B.Section("preload: nothing flows until the seat lets go");
	{
		FShimStackSpec S = BaseSpec();
		S.Shims = { { 44e-3, 0.15e-3 }, { 40e-3, 0.15e-3 } };
		S.SeatOffsetM = 0.10e-3;
		FShimStack Pre;
		Pre.Spec = S;
		Pre.Derive();
		S.SeatOffsetM = 0.0;
		FShimStack Flat;
		Flat.Spec = S;
		Flat.Derive();
		// Linear plate: the crack pressure is the pressure that lifts the flat stack by the offset.
		const double PFlat = SolveBisect([&](double P) { return Flat.LiftAt(P) - 0.10e-3; }, 0.0, 1.0e8);
		B.Printf("  0.10 mm preload: cracks at %.1f kPa; the flat stack lifts 0.10 mm at %.1f kPa", Pre.CrackPressurePa * 1e-3, PFlat * 1e-3);
		B.Check("crack pressure = pressure to lift the flat stack by the preload", Pre.CrackPressurePa / PFlat, 0.995, 1.005, "", "superposition (linear plate theory)");
		B.Check("no lift below the crack", Pre.LiftAt(0.9 * Pre.CrackPressurePa), 0.0, 0.0, "m", "seat holds");
		B.Check("lift above the crack = flat lift minus preload", Pre.LiftAt(2.0 * PFlat) / (Flat.LiftAt(2.0 * PFlat) - 0.10e-3), 0.995, 1.005, "", "superposition");
	}
}
