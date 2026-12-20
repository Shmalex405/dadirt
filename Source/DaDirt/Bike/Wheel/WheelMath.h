// WheelMath.h — the small amount of linear algebra the wheel needs.
//
// A 3-vector and a dense symmetric positive-definite solver (Cholesky). The
// spoked-wheel structure (SpokedWheel.h) is a few hundred degrees of freedom,
// solved once when a wheel is derived from its spec, never per step, so a
// plain dense solver is the right tool: simple, exact and deterministic.

#pragma once

#include <cmath>
#include <vector>

namespace DaBike::Wheel
{
	/** A 3-vector in the wheel frame: X forward, Y left (along the axle), Z up, metres or newtons. */
	struct FVec3
	{
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
	};

	inline FVec3 operator+(const FVec3& A, const FVec3& B) { return FVec3{ A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
	inline FVec3 operator-(const FVec3& A, const FVec3& B) { return FVec3{ A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
	inline FVec3 operator*(const FVec3& A, double S) { return FVec3{ A.X * S, A.Y * S, A.Z * S }; }
	inline double Dot(const FVec3& A, const FVec3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	inline FVec3 Cross(const FVec3& A, const FVec3& B)
	{
		return FVec3{ A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X };
	}
	inline double Length(const FVec3& A) { return std::sqrt(Dot(A, A)); }
	inline FVec3 Normalised(const FVec3& A)
	{
		const double L = Length(A);
		return L > 0.0 ? A * (1.0 / L) : FVec3{};
	}

	namespace WheelMath
	{
		/** Cholesky factor of a symmetric positive-definite N x N matrix stored
		 *  row-major in A (both triangles present; the lower one is overwritten
		 *  with L). Returns false, leaving A partly overwritten, if A is not
		 *  positive definite: for a structure that means it has a mechanism or
		 *  has buckled, which is exactly how the buckling search uses it. */
		bool CholeskyFactor(std::vector<double>& A, int N);

		/** Solves L L^T x = B in place (B becomes x), L from CholeskyFactor. */
		void CholeskySolve(const std::vector<double>& L, int N, std::vector<double>& B);
	}
}
