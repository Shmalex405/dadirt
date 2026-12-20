// ChassisGeometry.cpp — derive the front end from the published numbers,
// stand the bike on the ground at any travel; the "geometry" bench.

#include "Bike/Chassis/ChassisGeometry.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Chassis
{
	namespace GeometryDetail
	{
		/** Front-end unknowns the build solves for. */
		struct FFrontGuess
		{
			double AxisAngle = 0.0;   // steering axis to frame z
			double Offset = 0.0;      // total, axis to axle
			double AxleX = 0.0;       // front axle x at full extension
		};

		inline void ApplyFront(FChassis& C, const FFrontGuess& G)
		{
			C.SteeringAxisAngleRad = G.AxisAngle;
			C.SteeringAxisDir = FVec2(-std::sin(G.AxisAngle), std::cos(G.AxisAngle));
			C.TotalOffsetM = G.Offset;
			// Both tyres touch the ground when topped out, by definition of the frame axes
			const double AxleZ = C.Spec.Swingarm.RearAxleAtFullExtension.Z - C.Spec.RearTyreRadiusM + C.Spec.FrontTyreRadiusM;
			C.FrontAxleAtFullExtension = FVec2(G.AxleX, AxleZ);
			const FVec2 Forward(std::cos(G.AxisAngle), std::sin(G.AxisAngle));   // square to the axis, forward
			C.SteeringAxisPoint = C.FrontAxleAtFullExtension - Forward * G.Offset;
		}

		inline FVec2 PointOnAxisAtZ(const FChassis& C, double Z)
		{
			const double Lambda = (Z - C.SteeringAxisPoint.Z) / C.SteeringAxisDir.Z;
			return C.SteeringAxisPoint + C.SteeringAxisDir * Lambda;
		}
	}

	FVec2 FrontAxleAt(const FChassis& C, double ForkTravelM)
	{
		return C.FrontAxleAtFullExtension + C.SteeringAxisDir * ForkTravelM;
	}

	FVec2 RearAxleAt(const FChassis& C, double RearWheelTravelM)
	{
		return Plane::RotateY(C.Spec.Swingarm.RearAxleAtFullExtension, RotationAtWheelTravel(C.Rear, RearWheelTravelM));
	}

	FGroundPose PlaceOnGround(const FChassis& C, double ForkTravelM, double RearWheelTravelM, double FrontRadiusM, double RearRadiusM)
	{
		FGroundPose P;
		P.ForkTravelM = ForkTravelM;
		P.RearWheelTravelM = RearWheelTravelM;
		P.FrontAxle = FrontAxleAt(C, ForkTravelM);
		P.RearAxle = RearAxleAt(C, RearWheelTravelM);

		// Flat ground under both tyres: their common lower tangent. With the
		// downward normal n = (sin b, -cos b), tangency of both circles needs
		// n . (Cf - Cr) = Rr - Rf, so b = angle(Cf - Cr) + asin((Rr - Rf) / |Cf - Cr|).
		const FVec2 D = P.FrontAxle - P.RearAxle;
		const double Beta = Plane::PlotAngle(D) + std::asin(Clamp((RearRadiusM - FrontRadiusM) / D.Length(), -1.0, 1.0));
		P.GroundTangent = FVec2(std::cos(Beta), std::sin(Beta));
		P.GroundUp = FVec2(-std::sin(Beta), std::cos(Beta));
		P.PitchRad = Beta;   // ground rising toward the front, seen from the frame = frame nose down
		const FVec2 Down = P.GroundUp * -1.0;
		P.RearContact = P.RearAxle + Down * RearRadiusM;
		P.FrontContact = P.FrontAxle + Down * FrontRadiusM;
		P.GroundOrigin = P.RearContact + P.GroundTangent * (FVec2() - P.RearContact).Dot(P.GroundTangent);
		P.PivotHeightM = (FVec2() - P.GroundOrigin).Dot(P.GroundUp);
		P.RearContactX = FrameToGround(P, P.RearContact).X;
		P.FrontContactX = FrameToGround(P, P.FrontContact).X;
		P.WheelbaseM = P.FrontContactX - P.RearContactX;

		// Steering axis against the ground
		P.RakeRad = C.SteeringAxisAngleRad - Beta;
		FVec2 AxisOnGround;
		if (Plane::LineIntersect(C.SteeringAxisPoint, C.SteeringAxisDir, P.RearContact, P.GroundTangent, AxisOnGround))
		{
			P.TrailM = (AxisOnGround - P.FrontContact).Dot(P.GroundTangent);
		}
		P.NormalTrailM = P.TrailM * std::cos(P.RakeRad);
		return P;
	}

	FChassis BuildChassis(const FChassisSpec& Spec)
	{
		FChassis C;
		C.Spec = Spec;
		C.Rear = BuildRearLinkage(Spec.Swingarm, Spec.Linkage);

		const FFrontEndSpec& F = Spec.Front;
		GeometryDetail::FFrontGuess G;
		G.AxisAngle = F.RakeRad;
		G.Offset = Spec.FrontTyreRadiusM * std::sin(F.RakeRad) - F.TrailM * std::cos(F.RakeRad);
		G.AxleX = Spec.Swingarm.RearAxleAtFullExtension.X + F.WheelbaseM;
		// Each published number is nearly a function of one unknown (rake of the
		// axis angle, trail of the offset, wheelbase of the axle x), so a direct
		// correction converges geometrically; 60 passes reach machine precision.
		for (int It = 0; It < 60; ++It)
		{
			GeometryDetail::ApplyFront(C, G);
			const FGroundPose P = PlaceOnGround(C, Spec.GeometryPoseForkTravelM, Spec.GeometryPoseRearTravelM);
			G.AxisAngle += F.RakeRad - P.RakeRad;
			G.Offset -= (F.TrailM - P.TrailM) * std::cos(P.RakeRad);
			G.AxleX += F.WheelbaseM - P.WheelbaseM;
		}
		GeometryDetail::ApplyFront(C, G);
		const FGroundPose Check = PlaceOnGround(C, Spec.GeometryPoseForkTravelM, Spec.GeometryPoseRearTravelM);
		C.DeriveResidual = std::max({ std::fabs(Check.RakeRad - F.RakeRad), std::fabs(Check.TrailM - F.TrailM), std::fabs(Check.WheelbaseM - F.WheelbaseM) });

		C.AxleLugOffsetM = C.TotalOffsetM - F.TripleClampOffsetM;
		C.TopClampCentre = GeometryDetail::PointOnAxisAtZ(C, F.TopClampHeightM);
		C.BottomClampCentre = GeometryDetail::PointOnAxisAtZ(C, F.BottomClampHeightM);
		C.ForkLengthAtFullExtensionM = (C.TopClampCentre - C.SteeringAxisPoint).Dot(C.SteeringAxisDir);
		C.PivotHeightAtFullExtensionM = Spec.RearTyreRadiusM - Spec.Swingarm.RearAxleAtFullExtension.Z;
		return C;
	}

	FVec3 SteerPoint(const FChassis& C, const FVec3& P, double SteerRad)
	{
		// Rodrigues rotation about the axis through SteeringAxisPoint (y = 0),
		// unit direction K = (Dir.X, 0, Dir.Z).
		const double Kx = C.SteeringAxisDir.X;
		const double Kz = C.SteeringAxisDir.Z;
		const double Vx = P.X - C.SteeringAxisPoint.X;
		const double Vy = P.Y;
		const double Vz = P.Z - C.SteeringAxisPoint.Z;
		const double Cs = std::cos(SteerRad);
		const double Sn = std::sin(SteerRad);
		const double KdotV = Kx * Vx + Kz * Vz;
		// K x V
		const double Cx = -Kz * Vy;
		const double Cy = Kz * Vx - Kx * Vz;
		const double Cz = Kx * Vy;
		return FVec3(
			C.SteeringAxisPoint.X + Vx * Cs + Cx * Sn + Kx * KdotV * (1.0 - Cs),
			Vy * Cs + Cy * Sn,
			C.SteeringAxisPoint.Z + Vz * Cs + Cz * Sn + Kz * KdotV * (1.0 - Cs));
	}
}

// ---------------------------------------------------------------------------
// Bench
// ---------------------------------------------------------------------------

namespace DaBike::Chassis::GeometryBench
{
	inline double Mm(double M) { return M / KMmToM; }
	inline double Deg(double R) { return R / KDegToRad; }

	/** Seat height and ground clearance as a mechanic measures them, at a pose. */
	inline double SeatHeightM(const FChassis& C, const FGroundPose& P)
	{
		const double X = C.Spec.Touch.SeatHeightMeasureX;
		return FrameToGround(P, FVec2(X, SeatTopZAt(C.Spec.Touch, X))).Z;
	}
	inline double ClearanceM(const FChassis& C, const FGroundPose& P)
	{
		return FrameToGround(P, C.Spec.Shape.LowestPoint).Z;
	}
	/** Top of the bars: the grip's top surface (levers and perches sit at about the same height). */
	inline double BarTopM(const FChassis& C, const FGroundPose& P)
	{
		const FTouchPointsSpec& T = C.Spec.Touch;
		return FrameToGround(P, FVec2(T.GripCentre.X, T.GripCentre.Z + 0.5 * T.GripDiameterM)).Z;
	}

	inline void PoseRow(FBench& B, const FChassis& C, const char* Name, double Fork, double Rear)
	{
		const FGroundPose P = PlaceOnGround(C, Fork, Rear);
		B.Printf("  %-26s %5.0f %5.0f  %+6.2f  %6.2f  %6.1f  %6.1f  %7.1f  %6.1f  %6.1f", Name, Mm(Fork), Mm(Rear),
			-Deg(P.PitchRad), Deg(P.RakeRad), Mm(P.TrailM), Mm(P.NormalTrailM), Mm(P.WheelbaseM), Mm(P.PivotHeightM), Mm(SeatHeightM(C, P)));
	}
}

DABIKE_BENCH(ChassisGeometry, "geometry", "steering head, offset, trail, wheelbase, heights; geometry against fork and rear travel")
{
	using namespace DaBike;
	using namespace DaBike::Chassis;
	using namespace DaBike::Chassis::GeometryBench;

	const FChassisSpec Spec;
	const FChassis C = BuildChassis(Spec);
	const FFrontEndSpec& F = Spec.Front;

	B.Section("front end derived from rake 27.0 deg, trail 120 mm, wheelbase 1480 mm at the geometry pose");
	B.Printf("  geometry pose (bike alone at static sag): fork %.1f mm, rear %.1f mm", Mm(Spec.GeometryPoseForkTravelM), Mm(Spec.GeometryPoseRearTravelM));
	B.Printf("  steering axis leans %.2f deg back from the frame's z axis (the frame is level when topped out)", Deg(C.SteeringAxisAngleRad));
	B.Printf("  total offset (axis to axle, square to the axis) %.1f mm = triple clamps %.1f + axle bracket %.1f", Mm(C.TotalOffsetM), Mm(F.TripleClampOffsetM), Mm(C.AxleLugOffsetM));
	B.Printf("  front axle at full extension (%.1f, %.1f) mm; the photo shows (%.1f, %.1f)", Mm(C.FrontAxleAtFullExtension.X), Mm(C.FrontAxleAtFullExtension.Z),
		Mm(F.PhotoFrontAxleAtFullExtension.X), Mm(F.PhotoFrontAxleAtFullExtension.Z));
	B.Printf("  top clamp (%.1f, %.1f), bottom clamp (%.1f, %.1f) mm; head tube %.1f mm between clamp centres", Mm(C.TopClampCentre.X), Mm(C.TopClampCentre.Z),
		Mm(C.BottomClampCentre.X), Mm(C.BottomClampCentre.Z), Mm((C.TopClampCentre - C.BottomClampCentre).Length()));
	B.Printf("  fork length (axle to top-clamp centre along the axis) at full extension %.1f mm", Mm(C.ForkLengthAtFullExtensionM));
	B.Printf("  swingarm pivot %.1f mm above the ground, topped out; countershaft (%.1f, %.1f) mm", Mm(C.PivotHeightAtFullExtensionM),
		Mm(Spec.Drive.CountershaftCentre.X), Mm(Spec.Drive.CountershaftCentre.Z));

	const FGroundPose G = PlaceOnGround(C, Spec.GeometryPoseForkTravelM, Spec.GeometryPoseRearTravelM);
	B.Check("rake at the geometry pose", Deg(G.RakeRad), 27.0 - 1.0e-6, 27.0 + 1.0e-6, "deg", "[manual] 27.0 deg (solved for)");
	B.Check("trail at the geometry pose", Mm(G.TrailM), 120.0 - 1.0e-6, 120.0 + 1.0e-6, "mm", "[manual] 120 mm (solved for)");
	B.Check("wheelbase at the geometry pose", Mm(G.WheelbaseM), 1480.0 - 1.0e-6, 1480.0 + 1.0e-6, "mm", "[manual] 1480 mm (solved for)");
	B.Check("front axle: derived vs photo", Mm((C.FrontAxleAtFullExtension - F.PhotoFrontAxleAtFullExtension).Length()), 0.0, 20.0, "mm",
		"[measured, photo] independent of the derivation; +-1.5 % photo scale");
	B.Check("fork angle: derived axis vs photo tubes", Deg(C.SteeringAxisAngleRad - F.PhotoForkAngleInFrameRad), -1.5, 1.5, "deg", "[measured, photo] +-1 deg line fit, tubes parallel to the axis");
	B.Check("seat height at the geometry pose", Mm(SeatHeightM(C, G)), 950.0, 990.0, "mm", "[manual] 970 mm (Europe 965); +-20 mm photo and seat-foam edge");
	B.Check("ground clearance at the geometry pose", Mm(ClearanceM(C, G)), 335.0, 365.0, "mm", "[manual] 350 mm; +-15 mm photo");
	B.Check("top of the bars at the geometry pose", Mm(BarTopM(C, G)), 1250.0, 1300.0, "mm", "[manual] overall height 1275 mm; +-25 mm photo");
	B.Check("axle-bracket offset is a real bracket", Mm(C.AxleLugOffsetM), 15.0, 40.0, "mm",
		"[derived] Honda CRF250R 27.55 deg / 117 mm / 22 mm clamps implies 35 mm on the same tyre");
	B.Check("fork length topped out", Mm(C.ForkLengthAtFullExtensionM), 900.0, 980.0, "mm", "[manual, KTM] 2026 250 SX-F fork length 950 mm (48 mm USD, 310 mm travel)");

	B.Printf("  cross-check, Honda CRF250R 2027: R sin(rake) - trail cos(rake) = %.1f mm total offset with 22 mm clamps",
		Mm(Spec.FrontTyreRadiusM * std::sin(27.55 * KDegToRad) - 0.117 * std::cos(27.55 * KDegToRad)));

	B.Section("geometry against suspension travel (pitch + = nose up)");
	B.Printf("  pose                        fork  rear   pitch   rake   trail  n.trail  wheelb.  pivot h  seat h");
	B.Printf("                              mm    mm     deg     deg    mm     mm       mm       mm       mm");
	PoseRow(B, C, "topped out", 0.0, 0.0);
	PoseRow(B, C, "static sag (bike alone)", Spec.GeometryPoseForkTravelM, Spec.GeometryPoseRearTravelM);
	PoseRow(B, C, "race sag (80 kg rider)", 0.061, 0.089);   // sag bench, manual settings
	PoseRow(B, C, "hard braking, rear light", 0.200, 0.040);
	PoseRow(B, C, "fork bottomed, rear topped", F.ForkTravelM, 0.0);
	PoseRow(B, C, "accelerating, fork light", 0.030, 0.150);
	PoseRow(B, C, "landing, both bottomed", F.ForkTravelM, Spec.Swingarm.RearWheelTravelM);

	B.Section("rake (deg) over fork travel (rows) x rear travel (columns, mm)");
	B.Printf("  fork\\rear    0      50     100    150    200    250    295");
	const double RearCols[] = { 0.0, 0.05, 0.10, 0.15, 0.20, 0.25, 0.295 };
	for (double Fk = 0.0; Fk <= F.ForkTravelM + 1.0e-9; Fk += 0.05)
	{
		double V[7];
		for (int I = 0; I < 7; ++I) { V[I] = Deg(PlaceOnGround(C, Fk, RearCols[I]).RakeRad); }
		B.Printf("  %5.0f     %6.2f %6.2f %6.2f %6.2f %6.2f %6.2f %6.2f", Mm(Fk), V[0], V[1], V[2], V[3], V[4], V[5], V[6]);
	}
	B.Section("trail (mm) over fork travel x rear travel");
	B.Printf("  fork\\rear    0      50     100    150    200    250    295");
	for (double Fk = 0.0; Fk <= F.ForkTravelM + 1.0e-9; Fk += 0.05)
	{
		double V[7];
		for (int I = 0; I < 7; ++I) { V[I] = Mm(PlaceOnGround(C, Fk, RearCols[I]).TrailM); }
		B.Printf("  %5.0f     %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f", Mm(Fk), V[0], V[1], V[2], V[3], V[4], V[5], V[6]);
	}
	B.Section("wheelbase (mm) over fork travel x rear travel");
	B.Printf("  fork\\rear    0      50     100    150    200    250    295");
	for (double Fk = 0.0; Fk <= F.ForkTravelM + 1.0e-9; Fk += 0.05)
	{
		double V[7];
		for (int I = 0; I < 7; ++I) { V[I] = Mm(PlaceOnGround(C, Fk, RearCols[I]).WheelbaseM); }
		B.Printf("  %5.0f     %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f", Mm(Fk), V[0], V[1], V[2], V[3], V[4], V[5], V[6]);
	}
	const double D1 = PlaceOnGround(C, 0.15, 0.05).RakeRad - PlaceOnGround(C, 0.10, 0.05).RakeRad;
	B.Check("fork compression steepens the rake", Deg(D1), -10.0, -0.01, "deg per 50 mm", "geometry: the front drops, the axis tips forward (Cossalter ch. 1)");

	B.Section("steering axis");
	B.Printf("  handlebar angle -> front wheel's steer angle on the ground (upright): 10 deg -> %.2f, 20 -> %.2f, 30 -> %.2f, 43 (lock) -> %.2f",
		Deg(KinematicSteerAngleRad(10 * KDegToRad, G.RakeRad)), Deg(KinematicSteerAngleRad(20 * KDegToRad, G.RakeRad)),
		Deg(KinematicSteerAngleRad(30 * KDegToRad, G.RakeRad)), Deg(KinematicSteerAngleRad(43 * KDegToRad, G.RakeRad)));
	B.Printf("  flop factor trail sin(rake) cos(rake) = %.1f mm: gravity's lever for turning the bars further once they are turned", Mm(FlopFactorM(G.TrailM, G.RakeRad)));
	const FVec3 GripL = SteerPoint(C, Spec.Touch.GripCentre, 20.0 * KDegToRad);
	B.Printf("  left grip straight ahead (%.0f, %.0f, %.0f) mm; with the bars turned 20 deg left (%.0f, %.0f, %.0f) mm",
		Mm(Spec.Touch.GripCentre.X), Mm(Spec.Touch.GripCentre.Y), Mm(Spec.Touch.GripCentre.Z), Mm(GripL.X), Mm(GripL.Y), Mm(GripL.Z));
	const FVec3 OnAxis(C.TopClampCentre.X, 0.0, C.TopClampCentre.Z);
	const FVec3 Turned = SteerPoint(C, OnAxis, 0.7);
	B.Check("a point on the steering axis does not move when steered", Mm(std::sqrt(Square(Turned.X - OnAxis.X) + Square(Turned.Y) + Square(Turned.Z - OnAxis.Z))), 0.0, 1.0e-9, "mm", "rotation about the axis");
}
