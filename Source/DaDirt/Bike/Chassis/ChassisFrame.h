// ChassisFrame.h — the frame every chassis number is given in, and the small
// vector types the chassis uses. Read this before any other chassis header.
//
// THE FRAME (shared with the rider and the multibody; docs/bike/Chassis.md §1)
//   - 3D, right-handed: x forward, y left, z up, metres.
//   - Origin: the swingarm pivot axis, on the bike's centre plane (y = 0).
//   - Axes: aligned with flat ground when the bike stands on both wheels with
//     both suspensions fully extended (unladen, topped out). In that pose the
//     ground is the plane z = -(pivot height), and both tyres touch it.
//   - The side view is the x-z plane at y = 0. Everything frame-fixed (steering
//     head, shock mounts, linkage mounts, countershaft, rider touch points) is
//     given in this frame.
//   - Rotations about +y follow the right-hand rule: a positive angle turns +x
//     toward -z. So a positive swingarm rotation lifts the rear axle (the
//     wheel moves up into the bike), and a positive frame pitch is nose DOWN.
//
// Suspension travel follows docs/bike/README.md: 0 at full extension,
// positive into compression. Fork travel is measured along the fork (the
// steering axis); rear wheel travel is the rear axle's rise along the frame's
// z axis, which is how manufacturers quote it.
//
// Tags on numbers: [manual] Yamaha's sheets and manuals, [catalogue] parts
// data, [measured] a magazine or a photo measurement (the photo is named),
// [derived] worked out here, [literature] a textbook or paper,
// [typical, confirm] a physically argued placeholder listed in
// docs/bike/Chassis.md "to confirm".

#pragma once

#include "Bike/Common/BikeCommon.h"

#include <cmath>

namespace DaBike::Chassis
{
	/** A point or direction in the side view (x forward, z up), metres. */
	struct FVec2
	{
		double X = 0.0;
		double Z = 0.0;

		FVec2() = default;
		FVec2(double InX, double InZ) : X(InX), Z(InZ) {}

		FVec2 operator+(const FVec2& O) const { return FVec2(X + O.X, Z + O.Z); }
		FVec2 operator-(const FVec2& O) const { return FVec2(X - O.X, Z - O.Z); }
		FVec2 operator*(double S) const { return FVec2(X * S, Z * S); }
		double Dot(const FVec2& O) const { return X * O.X + Z * O.Z; }
		double Length() const { return std::sqrt(X * X + Z * Z); }
		FVec2 Normalized() const { const double L = Length(); return L > 0.0 ? FVec2(X / L, Z / L) : FVec2(); }
	};

	/** A point in the full 3D frame (x forward, y left, z up), metres. */
	struct FVec3
	{
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;

		FVec3() = default;
		FVec3(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
		FVec2 SideView() const { return FVec2(X, Z); }
	};

	/** Side-view helpers. Named namespace (not anonymous): unity builds. */
	namespace Plane
	{
		/** Moment about +y of a force F applied at R (right-hand rule): positive
		 *  turns +x toward -z, i.e. it would lift a point behind the origin. */
		inline double MomentY(const FVec2& R, const FVec2& F) { return R.Z * F.X - R.X * F.Z; }

		/** Velocity of point R on a body spinning at Omega about +y through the origin. */
		inline FVec2 CrossY(double Omega, const FVec2& R) { return FVec2(Omega * R.Z, -Omega * R.X); }

		/** Rotates P about +y by Angle (positive: +x toward -z). */
		inline FVec2 RotateY(const FVec2& P, double Angle)
		{
			const double C = std::cos(Angle);
			const double S = std::sin(Angle);
			return FVec2(C * P.X + S * P.Z, -S * P.X + C * P.Z);
		}

		/** Angle of a side-view vector, measured from +x toward +z (the ordinary
		 *  plot angle; NOT the +y rotation sense). */
		inline double PlotAngle(const FVec2& V) { return std::atan2(V.Z, V.X); }

		/** 2D cross product (x-z plot sense): A.X * B.Z - A.Z * B.X. */
		inline double Cross(const FVec2& A, const FVec2& B) { return A.X * B.Z - A.Z * B.X; }

		/** Intersection of circle (C0, R0) and circle (C1, R1). bLeft picks the
		 *  solution to the left of the line C0 -> C1 (positive Cross). Returns
		 *  false if the circles do not meet (a linkage at or past toggle). */
		inline bool CircleIntersect(const FVec2& C0, double R0, const FVec2& C1, double R1, bool bLeft, FVec2& Out)
		{
			const FVec2 D = C1 - C0;
			const double Dist = D.Length();
			if (Dist <= 0.0)
			{
				return false;
			}
			const double A = (R0 * R0 - R1 * R1 + Dist * Dist) / (2.0 * Dist);
			const double H2 = R0 * R0 - A * A;
			if (H2 < 0.0)
			{
				return false;
			}
			const double H = std::sqrt(H2);
			const FVec2 Along = D * (1.0 / Dist);
			const FVec2 Left(-Along.Z, Along.X);
			Out = C0 + Along * A + Left * (bLeft ? H : -H);
			return true;
		}

		/** Where line (P0, direction D0) meets line (P1, direction D1). Returns
		 *  false if they are parallel. */
		inline bool LineIntersect(const FVec2& P0, const FVec2& D0, const FVec2& P1, const FVec2& D1, FVec2& Out)
		{
			const double Den = Cross(D0, D1);
			if (std::fabs(Den) < 1.0e-15)
			{
				return false;
			}
			const double T = Cross(P1 - P0, D1) / Den;
			Out = P0 + D0 * T;
			return true;
		}
	}
}
