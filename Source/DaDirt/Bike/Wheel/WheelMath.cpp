// WheelMath.cpp — dense Cholesky for the spoked-wheel structure. Engine-free.

#include "Bike/Wheel/WheelMath.h"

namespace DaBike::Wheel::WheelMath
{
	bool CholeskyFactor(std::vector<double>& A, int N)
	{
		for (int J = 0; J < N; ++J)
		{
			double Diag = A[static_cast<size_t>(J) * N + J];
			for (int K = 0; K < J; ++K)
			{
				const double Ljk = A[static_cast<size_t>(J) * N + K];
				Diag -= Ljk * Ljk;
			}
			if (!(Diag > 0.0))
			{
				return false;
			}
			const double Ljj = std::sqrt(Diag);
			A[static_cast<size_t>(J) * N + J] = Ljj;
			const double InvLjj = 1.0 / Ljj;
			for (int I = J + 1; I < N; ++I)
			{
				double Sum = A[static_cast<size_t>(I) * N + J];
				const double* RowI = &A[static_cast<size_t>(I) * N];
				const double* RowJ = &A[static_cast<size_t>(J) * N];
				for (int K = 0; K < J; ++K)
				{
					Sum -= RowI[K] * RowJ[K];
				}
				A[static_cast<size_t>(I) * N + J] = Sum * InvLjj;
			}
		}
		return true;
	}

	void CholeskySolve(const std::vector<double>& L, int N, std::vector<double>& B)
	{
		// Forward: L y = b
		for (int I = 0; I < N; ++I)
		{
			double Sum = B[I];
			const double* RowI = &L[static_cast<size_t>(I) * N];
			for (int K = 0; K < I; ++K)
			{
				Sum -= RowI[K] * B[K];
			}
			B[I] = Sum / RowI[I];
		}
		// Back: L^T x = y
		for (int I = N - 1; I >= 0; --I)
		{
			double Sum = B[I];
			for (int K = I + 1; K < N; ++K)
			{
				Sum -= L[static_cast<size_t>(K) * N + I] * B[K];
			}
			B[I] = Sum / L[static_cast<size_t>(I) * N + I];
		}
	}
}
