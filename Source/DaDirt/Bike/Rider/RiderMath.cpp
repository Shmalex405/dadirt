// RiderMath.cpp — rotations, Euler decomposition and 6D algebra. Engine-free.

#include "Bike/Rider/RiderMath.h"

#include <algorithm>

namespace DaBike::Rider
{
	FMat3 FMat3::Inverse() const
	{
		const double Det = Determinant();
		const double S = 1.0 / Det;
		FMat3 R;
		R.M[0][0] = (M[1][1] * M[2][2] - M[1][2] * M[2][1]) * S;
		R.M[0][1] = (M[0][2] * M[2][1] - M[0][1] * M[2][2]) * S;
		R.M[0][2] = (M[0][1] * M[1][2] - M[0][2] * M[1][1]) * S;
		R.M[1][0] = (M[1][2] * M[2][0] - M[1][0] * M[2][2]) * S;
		R.M[1][1] = (M[0][0] * M[2][2] - M[0][2] * M[2][0]) * S;
		R.M[1][2] = (M[0][2] * M[1][0] - M[0][0] * M[1][2]) * S;
		R.M[2][0] = (M[1][0] * M[2][1] - M[1][1] * M[2][0]) * S;
		R.M[2][1] = (M[0][1] * M[2][0] - M[0][0] * M[2][1]) * S;
		R.M[2][2] = (M[0][0] * M[1][1] - M[0][1] * M[1][0]) * S;
		return R;
	}

	FMat3 PointMassInertia(double Mass, const FVec3& C)
	{
		const double C2 = Dot(C, C);
		FMat3 R;
		for (int I = 0; I < 3; ++I)
		{
			for (int J = 0; J < 3; ++J)
			{
				R.M[I][J] = Mass * ((I == J ? C2 : 0.0) - C[I] * C[J]);
			}
		}
		return R;
	}

	// ---------------------------------------------------------------------
	// Quaternions
	// ---------------------------------------------------------------------
	FQuatD FQuatD::AxisAngle(const FVec3& Axis, double AngleRad)
	{
		const FVec3 N = DaBike::Rider::Normalized(Axis);
		const double S = std::sin(0.5 * AngleRad);
		return { std::cos(0.5 * AngleRad), N.X * S, N.Y * S, N.Z * S };
	}

	FQuatD FQuatD::FromRotationVector(const FVec3& V)
	{
		const double Angle = Length(V);
		if (Angle < 1.0e-12)
		{
			// Second-order series keeps the quaternion unit to rounding.
			return FQuatD{ 1.0, 0.5 * V.X, 0.5 * V.Y, 0.5 * V.Z }.Normalized();
		}
		const double S = std::sin(0.5 * Angle) / Angle;
		return { std::cos(0.5 * Angle), V.X * S, V.Y * S, V.Z * S };
	}

	FQuatD FQuatD::FromMatrix(const FMat3& R)
	{
		// Shepperd's method: pick the largest diagonal combination for accuracy.
		const double Tr = R.M[0][0] + R.M[1][1] + R.M[2][2];
		FQuatD Q;
		if (Tr > 0.0)
		{
			const double S = std::sqrt(Tr + 1.0) * 2.0;
			Q.W = 0.25 * S;
			Q.X = (R.M[2][1] - R.M[1][2]) / S;
			Q.Y = (R.M[0][2] - R.M[2][0]) / S;
			Q.Z = (R.M[1][0] - R.M[0][1]) / S;
		}
		else if (R.M[0][0] > R.M[1][1] && R.M[0][0] > R.M[2][2])
		{
			const double S = std::sqrt(1.0 + R.M[0][0] - R.M[1][1] - R.M[2][2]) * 2.0;
			Q.W = (R.M[2][1] - R.M[1][2]) / S;
			Q.X = 0.25 * S;
			Q.Y = (R.M[0][1] + R.M[1][0]) / S;
			Q.Z = (R.M[0][2] + R.M[2][0]) / S;
		}
		else if (R.M[1][1] > R.M[2][2])
		{
			const double S = std::sqrt(1.0 + R.M[1][1] - R.M[0][0] - R.M[2][2]) * 2.0;
			Q.W = (R.M[0][2] - R.M[2][0]) / S;
			Q.X = (R.M[0][1] + R.M[1][0]) / S;
			Q.Y = 0.25 * S;
			Q.Z = (R.M[1][2] + R.M[2][1]) / S;
		}
		else
		{
			const double S = std::sqrt(1.0 + R.M[2][2] - R.M[0][0] - R.M[1][1]) * 2.0;
			Q.W = (R.M[1][0] - R.M[0][1]) / S;
			Q.X = (R.M[0][2] + R.M[2][0]) / S;
			Q.Y = (R.M[1][2] + R.M[2][1]) / S;
			Q.Z = 0.25 * S;
		}
		return Q.Normalized();
	}

	FVec3 FQuatD::Rotate(const FVec3& V) const
	{
		const FVec3 U{ X, Y, Z };
		const FVec3 T = Cross(U, V) * 2.0;
		return V + T * W + Cross(U, T);
	}

	FMat3 FQuatD::ToMatrix() const
	{
		FMat3 R;
		R.M[0][0] = 1.0 - 2.0 * (Y * Y + Z * Z);
		R.M[0][1] = 2.0 * (X * Y - W * Z);
		R.M[0][2] = 2.0 * (X * Z + W * Y);
		R.M[1][0] = 2.0 * (X * Y + W * Z);
		R.M[1][1] = 1.0 - 2.0 * (X * X + Z * Z);
		R.M[1][2] = 2.0 * (Y * Z - W * X);
		R.M[2][0] = 2.0 * (X * Z - W * Y);
		R.M[2][1] = 2.0 * (Y * Z + W * X);
		R.M[2][2] = 1.0 - 2.0 * (X * X + Y * Y);
		return R;
	}

	FVec3 FQuatD::ToRotationVector() const
	{
		FQuatD Q = *this;
		if (Q.W < 0.0)
		{
			Q = { -Q.W, -Q.X, -Q.Y, -Q.Z };
		}
		const double S = std::sqrt(Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z);
		if (S < 1.0e-12)
		{
			return { 2.0 * Q.X, 2.0 * Q.Y, 2.0 * Q.Z };
		}
		const double Angle = 2.0 * std::atan2(S, Q.W);
		return FVec3{ Q.X, Q.Y, Q.Z } * (Angle / S);
	}

	// ---------------------------------------------------------------------
	// Euler YXZ (intrinsic): R = Ry(a) Rx(b) Rz(c)
	// R[1][2] = -sin b; R[0][2] = sin a cos b; R[2][2] = cos a cos b;
	// R[1][0] = cos b sin c; R[1][1] = cos b cos c.
	// ---------------------------------------------------------------------
	FEulerYXZ EulerYXZFromMatrix(const FMat3& R)
	{
		FEulerYXZ E;
		const double Sb = -std::clamp(R.M[1][2], -1.0, 1.0);
		E.X = std::asin(Sb);
		if (std::fabs(Sb) < 0.9999999)
		{
			E.Y = std::atan2(R.M[0][2], R.M[2][2]);
			E.Z = std::atan2(R.M[1][0], R.M[1][1]);
		}
		else
		{
			// Gimbal lock: only a + c (or a - c) is defined; put it all in a.
			E.Y = std::atan2(-R.M[2][0], R.M[0][0]);
			E.Z = 0.0;
		}
		return E;
	}

	FMat3 MatrixFromEulerYXZ(const FEulerYXZ& E)
	{
		const FQuatD Q = FQuatD::AxisAngle({ 0, 1, 0 }, E.Y)
			* FQuatD::AxisAngle({ 1, 0, 0 }, E.X)
			* FQuatD::AxisAngle({ 0, 0, 1 }, E.Z);
		return Q.ToMatrix();
	}

	FMat3 EulerYXZRateJacobianChild(const FEulerYXZ& E)
	{
		// w_child = Rz(c)^T Rx(b)^T ey * adot + Rz(c)^T ex * bdot + ez * cdot
		const FQuatD Rz = FQuatD::AxisAngle({ 0, 0, 1 }, E.Z);
		const FQuatD Rx = FQuatD::AxisAngle({ 1, 0, 0 }, E.X);
		const FVec3 AxisY = Rz.Conjugate().Rotate(Rx.Conjugate().Rotate({ 0, 1, 0 }));
		const FVec3 AxisX = Rz.Conjugate().Rotate({ 1, 0, 0 });
		const FVec3 AxisZ{ 0, 0, 1 };
		return FMat3::FromColumns(AxisY, AxisX, AxisZ);
	}

	// ---------------------------------------------------------------------
	// 6x6
	// ---------------------------------------------------------------------
	FSVec FMat6::operator*(const FSVec& V) const
	{
		FSVec R;
		for (int I = 0; I < 6; ++I)
		{
			double S = 0.0;
			for (int J = 0; J < 6; ++J)
			{
				S += M[I][J] * V[J];
			}
			R[I] = S;
		}
		return R;
	}

	FMat6 FMat6::operator+(const FMat6& O) const
	{
		FMat6 R;
		for (int I = 0; I < 6; ++I)
		{
			for (int J = 0; J < 6; ++J)
			{
				R.M[I][J] = M[I][J] + O.M[I][J];
			}
		}
		return R;
	}

	FMat6 FMat6::operator-(const FMat6& O) const
	{
		FMat6 R;
		for (int I = 0; I < 6; ++I)
		{
			for (int J = 0; J < 6; ++J)
			{
				R.M[I][J] = M[I][J] - O.M[I][J];
			}
		}
		return R;
	}

	FMat6 FMat6::operator*(const FMat6& O) const
	{
		FMat6 R;
		for (int I = 0; I < 6; ++I)
		{
			for (int K = 0; K < 6; ++K)
			{
				const double A = M[I][K];
				if (A == 0.0)
				{
					continue;
				}
				for (int J = 0; J < 6; ++J)
				{
					R.M[I][J] += A * O.M[K][J];
				}
			}
		}
		return R;
	}

	FMat6 FMat6::Transposed() const
	{
		FMat6 R;
		for (int I = 0; I < 6; ++I)
		{
			for (int J = 0; J < 6; ++J)
			{
				R.M[I][J] = M[J][I];
			}
		}
		return R;
	}

	FMat6 RigidBodyInertia(double Mass, const FVec3& C, const FMat3& Ic)
	{
		// [ Ic + m cx cx^T , m cx ]
		// [ m cx^T         , m 1  ]
		const FMat3 Cx = FMat3::Skew(C);
		const FMat3 TopLeft = Ic + (Cx * Cx.Transposed()) * Mass;
		const FMat3 TopRight = Cx * Mass;
		const FMat3 BottomLeft = Cx.Transposed() * Mass;
		FMat6 R;
		for (int I = 0; I < 3; ++I)
		{
			for (int J = 0; J < 3; ++J)
			{
				R.M[I][J] = TopLeft.M[I][J];
				R.M[I][J + 3] = TopRight.M[I][J];
				R.M[I + 3][J] = BottomLeft.M[I][J];
				R.M[I + 3][J + 3] = (I == J) ? Mass : 0.0;
			}
		}
		return R;
	}

	FMat6 FXform::ToMat6() const
	{
		// [ E        0 ]
		// [ -E Rx    E ]
		const FMat3 Lower = (E * FMat3::Skew(R)) * -1.0;
		FMat6 X;
		for (int I = 0; I < 3; ++I)
		{
			for (int J = 0; J < 3; ++J)
			{
				X.M[I][J] = E.M[I][J];
				X.M[I + 3][J + 3] = E.M[I][J];
				X.M[I + 3][J] = Lower.M[I][J];
			}
		}
		return X;
	}

	bool InvertSmall(const double A[6][6], int N, double Out[6][6])
	{
		double W[6][12] = {};
		for (int I = 0; I < N; ++I)
		{
			for (int J = 0; J < N; ++J)
			{
				W[I][J] = A[I][J];
			}
			W[I][N + I] = 1.0;
		}
		for (int Col = 0; Col < N; ++Col)
		{
			int Pivot = Col;
			for (int I = Col + 1; I < N; ++I)
			{
				if (std::fabs(W[I][Col]) > std::fabs(W[Pivot][Col]))
				{
					Pivot = I;
				}
			}
			if (std::fabs(W[Pivot][Col]) < 1.0e-300)
			{
				return false;
			}
			if (Pivot != Col)
			{
				for (int J = 0; J < 2 * N; ++J)
				{
					std::swap(W[Pivot][J], W[Col][J]);
				}
			}
			const double Inv = 1.0 / W[Col][Col];
			for (int J = 0; J < 2 * N; ++J)
			{
				W[Col][J] *= Inv;
			}
			for (int I = 0; I < N; ++I)
			{
				if (I == Col)
				{
					continue;
				}
				const double F = W[I][Col];
				if (F == 0.0)
				{
					continue;
				}
				for (int J = 0; J < 2 * N; ++J)
				{
					W[I][J] -= F * W[Col][J];
				}
			}
		}
		for (int I = 0; I < N; ++I)
		{
			for (int J = 0; J < N; ++J)
			{
				Out[I][J] = W[I][N + J];
			}
		}
		return true;
	}
}
