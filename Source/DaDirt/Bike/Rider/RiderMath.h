// RiderMath.h — 3D vectors, rotations and 6D spatial algebra for the rider.
//
// Plain C++20, no Unreal headers (docs/bike/README.md rules). Everything is
// double precision: the rider is a 43-degree-of-freedom chain integrated at
// 960 Hz, and float rounding through sixteen bodies is visible in the
// momentum audit (docs/bike/Rider.md, "conservation").
//
// Conventions (Featherstone, "Rigid Body Dynamics Algorithms", 2008):
// - A spatial MOTION vector is [angular; linear] = [w; v], with v the velocity
//   of the body point at the frame origin. A spatial FORCE is [moment; force]
//   = [n; f], the moment taken about the frame origin.
// - FXform X maps motion coordinates from frame A (parent) to frame B (child):
//   E is the rotation taking A coordinates to B coordinates, R the position of
//   B's origin in A coordinates. X^T maps forces from B back to A.

#pragma once

#include <cmath>

namespace DaBike::Rider
{
	// ---------------------------------------------------------------------
	// 3-vectors and 3x3 matrices
	// ---------------------------------------------------------------------
	struct FVec3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;

		constexpr FVec3() = default;
		constexpr FVec3(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}

		double& operator[](int I) { return I == 0 ? X : (I == 1 ? Y : Z); }
		double operator[](int I) const { return I == 0 ? X : (I == 1 ? Y : Z); }

		FVec3 operator+(const FVec3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
		FVec3 operator-(const FVec3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
		FVec3 operator-() const { return { -X, -Y, -Z }; }
		FVec3 operator*(double S) const { return { X * S, Y * S, Z * S }; }
		FVec3 operator/(double S) const { return { X / S, Y / S, Z / S }; }
		FVec3& operator+=(const FVec3& O) { X += O.X; Y += O.Y; Z += O.Z; return *this; }
		FVec3& operator-=(const FVec3& O) { X -= O.X; Y -= O.Y; Z -= O.Z; return *this; }
		FVec3& operator*=(double S) { X *= S; Y *= S; Z *= S; return *this; }
	};

	inline FVec3 operator*(double S, const FVec3& V) { return V * S; }
	inline double Dot(const FVec3& A, const FVec3& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	inline FVec3 Cross(const FVec3& A, const FVec3& B)
	{
		return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X };
	}
	inline double Length(const FVec3& V) { return std::sqrt(Dot(V, V)); }
	inline FVec3 Normalized(const FVec3& V)
	{
		const double L = Length(V);
		return L > 0.0 ? V / L : FVec3{};
	}

	/** Row-major 3x3. */
	struct FMat3
	{
		double M[3][3] = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } };

		static FMat3 Identity()
		{
			FMat3 R;
			R.M[0][0] = R.M[1][1] = R.M[2][2] = 1.0;
			return R;
		}
		static FMat3 Diagonal(double A, double B, double C)
		{
			FMat3 R;
			R.M[0][0] = A;
			R.M[1][1] = B;
			R.M[2][2] = C;
			return R;
		}
		/** The cross-product matrix: Skew(a) * b == Cross(a, b). */
		static FMat3 Skew(const FVec3& A)
		{
			FMat3 R;
			R.M[0][1] = -A.Z; R.M[0][2] = A.Y;
			R.M[1][0] = A.Z;  R.M[1][2] = -A.X;
			R.M[2][0] = -A.Y; R.M[2][1] = A.X;
			return R;
		}
		static FMat3 FromColumns(const FVec3& C0, const FVec3& C1, const FVec3& C2)
		{
			FMat3 R;
			for (int I = 0; I < 3; ++I)
			{
				R.M[I][0] = C0[I];
				R.M[I][1] = C1[I];
				R.M[I][2] = C2[I];
			}
			return R;
		}

		FVec3 Column(int J) const { return { M[0][J], M[1][J], M[2][J] }; }

		FVec3 operator*(const FVec3& V) const
		{
			return { M[0][0] * V.X + M[0][1] * V.Y + M[0][2] * V.Z,
					 M[1][0] * V.X + M[1][1] * V.Y + M[1][2] * V.Z,
					 M[2][0] * V.X + M[2][1] * V.Y + M[2][2] * V.Z };
		}
		FMat3 operator*(const FMat3& O) const
		{
			FMat3 R;
			for (int I = 0; I < 3; ++I)
			{
				for (int J = 0; J < 3; ++J)
				{
					R.M[I][J] = M[I][0] * O.M[0][J] + M[I][1] * O.M[1][J] + M[I][2] * O.M[2][J];
				}
			}
			return R;
		}
		FMat3 operator+(const FMat3& O) const
		{
			FMat3 R;
			for (int I = 0; I < 3; ++I)
			{
				for (int J = 0; J < 3; ++J)
				{
					R.M[I][J] = M[I][J] + O.M[I][J];
				}
			}
			return R;
		}
		FMat3 operator-(const FMat3& O) const
		{
			FMat3 R;
			for (int I = 0; I < 3; ++I)
			{
				for (int J = 0; J < 3; ++J)
				{
					R.M[I][J] = M[I][J] - O.M[I][J];
				}
			}
			return R;
		}
		FMat3 operator*(double S) const
		{
			FMat3 R;
			for (int I = 0; I < 3; ++I)
			{
				for (int J = 0; J < 3; ++J)
				{
					R.M[I][J] = M[I][J] * S;
				}
			}
			return R;
		}
		FMat3 Transposed() const
		{
			FMat3 R;
			for (int I = 0; I < 3; ++I)
			{
				for (int J = 0; J < 3; ++J)
				{
					R.M[I][J] = M[J][I];
				}
			}
			return R;
		}
		double Determinant() const
		{
			return M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1])
				 - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0])
				 + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
		}
		/** Inverse by cofactors; the caller guarantees it is not singular. */
		FMat3 Inverse() const;
	};

	/** Inertia of point mass M at offset C, about the origin: M (|C|^2 1 - C C^T). */
	FMat3 PointMassInertia(double Mass, const FVec3& C);

	// ---------------------------------------------------------------------
	// Unit quaternions (w, x, y, z), active rotations
	// ---------------------------------------------------------------------
	struct FQuatD
	{
		double W = 1.0, X = 0.0, Y = 0.0, Z = 0.0;

		static FQuatD Identity() { return {}; }
		static FQuatD AxisAngle(const FVec3& Axis, double AngleRad);
		/** The rotation vector V (axis * angle) as a quaternion: exp(V/2). */
		static FQuatD FromRotationVector(const FVec3& V);
		static FQuatD FromMatrix(const FMat3& R);

		FQuatD operator*(const FQuatD& O) const
		{
			return { W * O.W - X * O.X - Y * O.Y - Z * O.Z,
					 W * O.X + X * O.W + Y * O.Z - Z * O.Y,
					 W * O.Y - X * O.Z + Y * O.W + Z * O.X,
					 W * O.Z + X * O.Y - Y * O.X + Z * O.W };
		}
		FQuatD Conjugate() const { return { W, -X, -Y, -Z }; }
		FQuatD Normalized() const
		{
			const double L = std::sqrt(W * W + X * X + Y * Y + Z * Z);
			return { W / L, X / L, Y / L, Z / L };
		}
		FVec3 Rotate(const FVec3& V) const;
		FMat3 ToMatrix() const;
		/** Axis * angle, angle in [0, pi]. */
		FVec3 ToRotationVector() const;
	};

	// ---------------------------------------------------------------------
	// Euler angles: intrinsic Y then X' then Z''. R = Ry(A) Rx(B) Rz(C).
	// This is the anatomical sequence used for every ball joint (flexion about
	// the mediolateral axis first, then ab/adduction, then axial rotation).
	// ---------------------------------------------------------------------
	struct FEulerYXZ
	{
		double Y = 0.0;   // first, about the parent's y (mediolateral)
		double X = 0.0;   // second, about the once-rotated x (anteroposterior)
		double Z = 0.0;   // third, about the twice-rotated z (long axis)
	};
	FEulerYXZ EulerYXZFromMatrix(const FMat3& R);
	FMat3 MatrixFromEulerYXZ(const FEulerYXZ& E);
	/** Columns: the three Euler axes expressed in CHILD coordinates, so that
	 *  w_child = J * [Ydot, Xdot, Zdot]. */
	FMat3 EulerYXZRateJacobianChild(const FEulerYXZ& E);

	// ---------------------------------------------------------------------
	// Spatial (6D) vectors and matrices
	// ---------------------------------------------------------------------
	struct FSVec
	{
		FVec3 A;   // angular part: w for motion, moment n for force
		FVec3 L;   // linear part:  v for motion, force f for force

		FSVec operator+(const FSVec& O) const { return { A + O.A, L + O.L }; }
		FSVec operator-(const FSVec& O) const { return { A - O.A, L - O.L }; }
		FSVec operator*(double S) const { return { A * S, L * S }; }
		FSVec& operator+=(const FSVec& O) { A += O.A; L += O.L; return *this; }
		FSVec& operator-=(const FSVec& O) { A -= O.A; L -= O.L; return *this; }
		double operator[](int I) const { return I < 3 ? A[I] : L[I - 3]; }
		double& operator[](int I) { return I < 3 ? A[I] : L[I - 3]; }
	};

	/** Motion cross motion: (v x m). */
	inline FSVec CrossMotion(const FSVec& V, const FSVec& M)
	{
		return { Cross(V.A, M.A), Cross(V.A, M.L) + Cross(V.L, M.A) };
	}
	/** Motion cross force: (v x* f). */
	inline FSVec CrossForce(const FSVec& V, const FSVec& F)
	{
		return { Cross(V.A, F.A) + Cross(V.L, F.L), Cross(V.A, F.L) };
	}
	/** Power of force F on motion V. */
	inline double DotSV(const FSVec& V, const FSVec& F) { return Dot(V.A, F.A) + Dot(V.L, F.L); }

	/** Dense 6x6, row-major. Articulated inertias are general symmetric 6x6. */
	struct FMat6
	{
		double M[6][6] = {};

		static FMat6 Zero() { return {}; }
		FSVec operator*(const FSVec& V) const;
		FMat6 operator+(const FMat6& O) const;
		FMat6 operator-(const FMat6& O) const;
		FMat6 operator*(const FMat6& O) const;
		FMat6 Transposed() const;
	};

	/** Rigid-body spatial inertia at the body frame origin, from mass, the
	 *  centre of mass C and the rotational inertia Ic about the centre of mass. */
	FMat6 RigidBodyInertia(double Mass, const FVec3& C, const FMat3& Ic);

	/** Plucker transform from frame A (parent) to frame B (child). */
	struct FXform
	{
		FMat3 E = FMat3::Identity();   // A coordinates -> B coordinates
		FVec3 R;                       // B origin, in A coordinates

		FSVec ApplyMotion(const FSVec& V) const { return { E * V.A, E * (V.L - Cross(R, V.A)) }; }
		/** Force from B coordinates back to A coordinates (X^T f). */
		FSVec ApplyTransposeForce(const FSVec& F) const
		{
			const FMat3 Et = E.Transposed();
			const FVec3 Fa = Et * F.L;
			return { Et * F.A + Cross(R, Fa), Fa };
		}
		FMat6 ToMat6() const;
	};

	// ---------------------------------------------------------------------
	// Small dense solves for joint-space blocks (n <= 6)
	// ---------------------------------------------------------------------
	/** Inverts the symmetric positive-definite N x N matrix A (row-major,
	 *  stride 6) into Out by Gauss-Jordan with partial pivoting. Returns false
	 *  if A is singular. */
	bool InvertSmall(const double A[6][6], int N, double Out[6][6]);
}
