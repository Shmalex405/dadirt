// ChassisMass.cpp — the parts list, the posed rider, CoG and inertia; the
// "mass" bench.

#include "Bike/Chassis/ChassisMass.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Chassis
{
	namespace MassDetail
	{
		/** Winter (2009) Table 4.1: one segment, per side for limbs. */
		struct FSegment
		{
			double MassFrac;     // of body mass
			double LengthFrac;   // of standing height
			double ComFrac;      // centre of mass from the proximal joint, of segment length
			double GyrFrac;      // radius of gyration about the CoM, of segment length
		};
		inline constexpr FSegment KHand{ 0.006, 0.108, 0.506, 0.297 };
		inline constexpr FSegment KForearm{ 0.016, 0.146, 0.430, 0.303 };
		inline constexpr FSegment KUpperArm{ 0.028, 0.186, 0.436, 0.322 };
		inline constexpr FSegment KFoot{ 0.0145, 0.152, 0.500, 0.475 };
		inline constexpr FSegment KShank{ 0.0465, 0.246, 0.433, 0.302 };
		inline constexpr FSegment KThigh{ 0.100, 0.245, 0.433, 0.323 };
		// Head and neck: C7 to the ear canal (0.936 H - 0.818 H), CoM at the ear canal
		inline constexpr FSegment KHeadNeck{ 0.081, 0.118, 1.000, 0.495 };
		// Trunk (thorax, abdomen, pelvis): hip (greater trochanter, 0.530 H) to shoulder
		// (0.818 H), CoM at half way. Its radius of gyration is not in Winter's table:
		// a uniform rod's 1/sqrt(12) [typical, confirm].
		inline constexpr FSegment KTrunk{ 0.497, 0.288, 0.500, 0.289 };
		inline constexpr double KShoulderWidthFrac = 0.259;   // biacromial width / height (Winter Fig. 4.1)

		inline FVec2 Lerp(const FVec2& A, const FVec2& B, double T) { return A + (B - A) * T; }

		/** Sums one segment (both sides if bPair) into the rider's moments. */
		struct FAccum
		{
			double M = 0.0;
			FVec2 Mx;
			double OwnI = 0.0;
			void Add(double Mass, const FVec2& At, double Gyr)
			{
				M += Mass;
				Mx = Mx + At * Mass;
				OwnI += Mass * Gyr * Gyr;
			}
		};

		inline FVec2 BoxCentre(const FVec2& A, const FVec2& B) { return (A + B) * 0.5; }
	}

	const char* MassBodyName(EMassBody Body)
	{
		switch (Body)
		{
		case EMassBody::Frame: return "frame (sprung)";
		case EMassBody::Steering: return "steering (sprung)";
		case EMassBody::ForkLower: return "fork lowers";
		case EMassBody::FrontWheel: return "front wheel";
		case EMassBody::Swingarm: return "swingarm";
		case EMassBody::RearWheel: return "rear wheel";
		case EMassBody::RelayArm: return "relay arm";
		case EMassBody::ConnectingRod: return "connecting rod";
		default: return "?";
		}
	}

	std::vector<FMassItem> ReferenceBikeParts(const FChassis& C, const FBikeMassSpec& Spec)
	{
		using MassDetail::BoxCentre;
		const FChassisSpec& S = C.Spec;
		const FVec2 U = C.SteeringAxisDir;
		const FVec2 Fwd(std::cos(C.SteeringAxisAngleRad), std::sin(C.SteeringAxisAngleRad));   // square to the axis
		const FVec2 TubeTop = C.TopClampCentre + Fwd * S.Front.TripleClampOffsetM;               // fork-tube axis at the top clamp
		const FVec2 Axle = C.FrontAxleAtFullExtension;
		const FVec2 RearAxle = S.Swingarm.RearAxleAtFullExtension;
		const FRearLinkage& L = C.Rear;
		const double Mm = KMmToM;

		std::vector<FMassItem> P;
		auto Add = [&P](const char* Name, EMassBody Body, double Kg, FVec2 At, FVec3 Size, const char* Src)
		{
			FMassItem I;
			I.Name = Name; I.Body = Body; I.MassKg = Kg; I.CoG = At; I.SizeM = Size; I.Source = Src;
			P.push_back(I);
		};

		// --- Frame body (sprung) ---
		Add("engine with 1.2 L oil", EMassBody::Frame, 27.0, FVec2(170 * Mm, 100 * Mm), FVec3(0.36, 0.30, 0.42),
			"[typical, confirm] 250F four-strokes 26-29 kg with oil; CoG near the crank, toward the rear-slanted cylinder (photo)");
		Add("main frame, aluminium beam", EMassBody::Frame, 10.0, FVec2(280 * Mm, 280 * Mm), FVec3(0.75, 0.30, 0.75),
			"[typical, confirm] aluminium MX beam frames 9-11 kg; centroid between head tube and pivot section (photo)");
		Add("rear subframe", EMassBody::Frame, 1.5, FVec2(-300 * Mm, 380 * Mm), FVec3(0.55, 0.20, 0.25), "[typical, confirm]");
		Add("fuel tank, empty", EMassBody::Frame, 1.2, FVec2(20 * Mm, 380 * Mm), FVec3(0.35, 0.25, 0.20),
			"[typical, confirm] YZ-F tank sits under the seat front, over the shock (mass centralisation)");
		Add("fuel, 6.2 L", EMassBody::Frame, 4.6, FVec2(20 * Mm, 360 * Mm), FVec3(0.30, 0.22, 0.12), "[derived] 6.2 L x 0.74 kg/L (Reference250 §1)");
		Add("airbox, filter, throttle body", EMassBody::Frame, 1.8, FVec2(330 * Mm, 400 * Mm), FVec3(0.30, 0.22, 0.25),
			"[typical, confirm] YZ-F intake is at the front, under the tank cover");
		Add("radiators, coolant, hoses", EMassBody::Frame, 3.2, FVec2(450 * Mm, 300 * Mm), FVec3(0.12, 0.40, 0.30), "[typical, confirm] behind the shrouds");
		Add("exhaust header", EMassBody::Frame, 1.5, FVec2(200 * Mm, 170 * Mm), FVec3(0.40, 0.15, 0.30), "[typical, confirm]");
		Add("silencer", EMassBody::Frame, 2.0, FVec2(-480 * Mm, 280 * Mm), FVec3(0.45, 0.12, 0.12), "[typical, confirm] position from the photo");
		Add("seat", EMassBody::Frame, 1.2, FVec2(-150 * Mm, 460 * Mm), FVec3(0.70, 0.22, 0.08), "[typical, confirm]");
		Add("bodywork (shrouds, side panels, rear fender)", EMassBody::Frame, 2.2, FVec2(-150 * Mm, 420 * Mm), FVec3(1.10, 0.35, 0.20), "[typical, confirm]");
		Add("battery 2.4 Ah", EMassBody::Frame, 0.7, FVec2(-150 * Mm, 300 * Mm), FVec3(0.10, 0.07, 0.09), "[typical, confirm] Li-ion, under the seat");
		Add("wiring, ECU, coil, regulator", EMassBody::Frame, 1.0, FVec2(100 * Mm, 300 * Mm), FVec3(0.40, 0.20, 0.30), "[typical, confirm]");
		Add("footpegs and mounts", EMassBody::Frame, 1.0, S.Touch.FootpegCentre.SideView(), FVec3(0.06, 0.40, 0.04), "[typical, confirm] position from the photo");
		Add("brake pedal, rear master cylinder", EMassBody::Frame, 0.8, FVec2(100 * Mm, -50 * Mm), FVec3(0.30, 0.05, 0.10), "[typical, confirm]");
		Add("shift lever", EMassBody::Frame, 0.3, FVec2(150 * Mm, -50 * Mm), FVec3(0.20, 0.03, 0.05), "[typical, confirm]");
		Add("drive chain 520", EMassBody::Frame, 1.7, (S.Drive.CountershaftCentre + RearAxle) * 0.5, FVec3(0.80, 0.02, 0.25),
			"[typical, confirm] 520 O/X-ring ~15 g per link; lumped on the frame");
		Add("shock with spring and reservoir", EMassBody::Frame, 4.2, MassDetail::Lerp(L.S0, L.T, 0.6), FVec3(0.08, 0.10, 0.40),
			"[typical, confirm] KYB 50 mm shock and steel spring; mass mostly at the top (body, reservoir)");

		// --- Steering body (sprung, turns with the bars) ---
		Add("triple clamps, stem, bearings", EMassBody::Steering, 2.2, BoxCentre(C.TopClampCentre, C.BottomClampCentre) + Fwd * (0.5 * S.Front.TripleClampOffsetM),
			FVec3(0.10, 0.25, 0.23), "[typical, confirm] forged aluminium clamps");
		Add("handlebar, controls, master cylinders", EMassBody::Steering, 2.2, FVec2(420 * Mm, 730 * Mm), FVec3(0.10, 0.80, 0.10),
			"[typical, confirm] aluminium bar ~0.9 kg, levers, perches, throttle, hydraulic clutch and brake masters");
		Add("fork uppers (outer tubes, cartridges, springs, oil)", EMassBody::Steering, 5.8, TubeTop - U * 0.24, FVec3(0.07, 0.25, 0.50),
			"[typical, confirm] KYB 48 mm SSS, 2 x 2.9 kg");
		Add("number plate, front fender", EMassBody::Steering, 0.6, FVec2(670 * Mm, 500 * Mm), FVec3(0.40, 0.18, 0.30), "[typical, confirm]");

		// --- Front unsprung ---
		Add("fork lowers (inner tubes, axle brackets, guards)", EMassBody::ForkLower, 3.2, Axle + U * 0.15 - Fwd * C.AxleLugOffsetM, FVec3(0.07, 0.25, 0.40),
			"[typical, confirm] 2 x 1.6 kg");
		Add("front caliper, bracket, pads", EMassBody::ForkLower, 0.6, Axle + FVec2(-0.09, 0.08), FVec3(0.10, 0.05, 0.08), "[typical, confirm] twin-piston Nissin");
		FMassItem FW;
		FW.Name = "front wheel (tyre 3.8 kg, tube, rim, spokes, hub, 270 mm disc, axle)"; FW.Body = EMassBody::FrontWheel; FW.MassKg = 7.7;
		FW.CoG = Axle; FW.SizeM = FVec3(2.0 * S.FrontTyreRadiusM, 0.09, 2.0 * S.FrontTyreRadiusM);
		FW.OwnIyyKgM2 = Spec.Wheels.FrontSpinKgM2;
		FW.Source = "[typical, confirm] tyre 3.8 kg from SoilPhysics 6b; the Wheel area owns the build-up";
		P.push_back(FW);

		// --- Rear unsprung ---
		Add("swingarm, aluminium, with bearings and slider", EMassBody::Swingarm, 4.6, RearAxle * 0.40 + FVec2(0.0, -0.01), FVec3(0.60, 0.23, 0.08),
			"[typical, confirm] cast/extruded aluminium MX swingarms 4-5 kg; CoG 40 % back (tapering)");
		Add("rear caliper, bracket, pads", EMassBody::Swingarm, 0.5, RearAxle + FVec2(0.06, 0.09), FVec3(0.10, 0.05, 0.08), "[typical, confirm] (2027: 180 g lighter than 2026 [manual])");
		Add("chain guide", EMassBody::Swingarm, 0.25, RearAxle * 0.70 + FVec2(0.0, -0.06), FVec3(0.15, 0.03, 0.06), "[typical, confirm]");
		FMassItem RW;
		RW.Name = "rear wheel (tyre 5.5 kg, tube, rim, spokes, hub, 49T, 220 mm disc, axle)"; RW.Body = EMassBody::RearWheel; RW.MassKg = 10.4;
		RW.CoG = RearAxle; RW.SizeM = FVec3(2.0 * S.RearTyreRadiusM, 0.11, 2.0 * S.RearTyreRadiusM);
		RW.OwnIyyKgM2 = Spec.Wheels.RearSpinKgM2;
		RW.Source = "[typical, confirm] tyre 5.5 kg from SoilPhysics 6b; the Wheel area owns the build-up";
		P.push_back(RW);
		Add("relay arm", EMassBody::RelayArm, S.Linkage.RelayArmMassKg, (L.R0 + L.A0 + L.S0) * (1.0 / 3.0), FVec3(0.09, 0.06, 0.07), "[typical, confirm]");
		Add("connecting rod", EMassBody::ConnectingRod, S.Linkage.RodMassKg, (L.A0 + L.F) * 0.5, FVec3(0.15, 0.04, 0.03), "[catalogue] 466 g (Luxon)");

		// --- Close the list against the manual's wet mass ---
		double Listed = 0.0;
		FVec2 FrameMoment;
		double FrameKg = 0.0;
		for (const FMassItem& I : P)
		{
			Listed += I.MassKg;
			if (I.Body == EMassBody::Frame)
			{
				FrameMoment = FrameMoment + I.CoG * I.MassKg;
				FrameKg += I.MassKg;
			}
		}
		Add("remainder: fasteners, hoses, cables, guards", EMassBody::Frame, Spec.WetMassKg - Listed, FrameMoment * (1.0 / FrameKg), FVec3(0.0, 0.0, 0.0),
			"[derived] 107 kg [manual] minus the parts above, spread like the frame body");
		return P;
	}

	FVec2 ItemPositionAt(const FChassis& C, const FMassItem& Item, double ForkTravelM, double RearWheelTravelM)
	{
		switch (Item.Body)
		{
		case EMassBody::Frame:
		case EMassBody::Steering:
			return Item.CoG;
		case EMassBody::ForkLower:
		case EMassBody::FrontWheel:
			return Item.CoG + C.SteeringAxisDir * ForkTravelM;
		case EMassBody::Swingarm:
			return Plane::RotateY(Item.CoG, RotationAtWheelTravel(C.Rear, RearWheelTravelM));
		case EMassBody::RearWheel:
			return Item.CoG + (RearAxleAt(C, RearWheelTravelM) - C.Spec.Swingarm.RearAxleAtFullExtension);
		case EMassBody::RelayArm:
		case EMassBody::ConnectingRod:
		{
			const FRearState St = SolveRearAtWheelTravel(C.Rear, RearWheelTravelM);
			if (!St.bValid)
			{
				return Item.CoG;
			}
			const FRearLinkage& L = C.Rear;
			// Rigid-body transform of the part: pivot point and turn angle
			const FVec2 From0 = Item.Body == EMassBody::RelayArm ? L.R0 : L.F;
			const FVec2 From1 = Item.Body == EMassBody::RelayArm ? St.RelayPivot : L.F;
			const double Turn = Item.Body == EMassBody::RelayArm
				? Plane::PlotAngle(St.RodPin - St.RelayPivot) - Plane::PlotAngle(L.A0 - L.R0)
				: Plane::PlotAngle(St.RodPin - L.F) - Plane::PlotAngle(L.A0 - L.F);
			const FVec2 V = Item.CoG - From0;
			return From1 + FVec2(std::cos(Turn) * V.X - std::sin(Turn) * V.Z, std::sin(Turn) * V.X + std::cos(Turn) * V.Z);
		}
		default:
			return Item.CoG;
		}
	}

	double ItemOwnIyy(const FMassItem& Item)
	{
		return Item.OwnIyyKgM2 >= 0.0 ? Item.OwnIyyKgM2 : Item.MassKg * (Square(Item.SizeM.X) + Square(Item.SizeM.Z)) / 12.0;
	}

	FBikeMassProps ComputeBikeMass(const FChassis& C, const std::vector<FMassItem>& Parts, double ForkTravelM, double RearWheelTravelM)
	{
		FBikeMassProps R;
		std::array<FVec2, static_cast<int>(EMassBody::Count)> Moment{};
		std::array<FVec2, static_cast<int>(EMassBody::Count)> At{};
		// No allocation: positions are recomputed in the second pass (pure and cheap)
		for (const FMassItem& I : Parts)
		{
			const FVec2 X = ItemPositionAt(C, I, ForkTravelM, RearWheelTravelM);
			const int B = static_cast<int>(I.Body);
			R.Bodies[B].MassKg += I.MassKg;
			Moment[B] = Moment[B] + X * I.MassKg;
			R.TotalKg += I.MassKg;
			R.CoG = R.CoG + X * I.MassKg;
		}
		R.CoG = R.CoG * (1.0 / R.TotalKg);
		for (int B = 0; B < static_cast<int>(EMassBody::Count); ++B)
		{
			if (R.Bodies[B].MassKg > 0.0)
			{
				R.Bodies[B].CoG = Moment[B] * (1.0 / R.Bodies[B].MassKg);
			}
			At[B] = R.Bodies[B].CoG;
		}
		for (const FMassItem& I : Parts)
		{
			const FVec2 X = ItemPositionAt(C, I, ForkTravelM, RearWheelTravelM);
			const int B = static_cast<int>(I.Body);
			const bool bWheel = I.Body == EMassBody::FrontWheel || I.Body == EMassBody::RearWheel;
			const double Own = ItemOwnIyy(I);
			R.Bodies[B].IyyKgM2 += Own + I.MassKg * (X - At[B]).Dot(X - At[B]);
			// The whole bike frozen: a wheel on free bearings does not turn with the frame
			R.IyyKgM2 += (bWheel ? 0.0 : Own) + I.MassKg * (X - R.CoG).Dot(X - R.CoG);
		}
		R.SprungKg = R.Bodies[static_cast<int>(EMassBody::Frame)].MassKg + R.Bodies[static_cast<int>(EMassBody::Steering)].MassKg;
		R.UnsprungFrontKg = R.Bodies[static_cast<int>(EMassBody::ForkLower)].MassKg + R.Bodies[static_cast<int>(EMassBody::FrontWheel)].MassKg;
		R.UnsprungRearKg = R.TotalKg - R.SprungKg - R.UnsprungFrontKg;
		return R;
	}

	FRiderPose PoseRider(const FChassis& C, const FRiderSpec& Rd, ERiderPosture Posture)
	{
		using namespace MassDetail;
		const double H = Rd.HeightM;
		const FTouchPointsSpec& T = C.Spec.Touch;
		FRiderPose P;
		P.Posture = Posture;
		P.MassKg = Rd.MassKg;

		// Feet: ball of the foot on the peg, ankle behind and above it
		P.Ball = T.FootpegCentre.SideView();
		P.Ankle = P.Ball + FVec2(-Rd.AnkleBehindBallFrac * H, Rd.AnkleAboveSoleFrac * H + Rd.BootSoleAndPegM);
		const double Thigh = KThigh.LengthFrac * H;
		const double Shank = KShank.LengthFrac * H;
		if (Posture == ERiderPosture::Seated)
		{
			P.Hip = FVec2(Rd.SeatedHipX, SeatTopZAt(T, Rd.SeatedHipX) + Rd.HipAboveSeatM);
		}
		else
		{
			// Knee bent by StandingKneeFlexRad: hip-to-ankle distance by the law of cosines
			const double D = std::sqrt(Thigh * Thigh + Shank * Shank + 2.0 * Thigh * Shank * std::cos(Rd.StandingKneeFlexRad));
			const double Dx = Rd.StandingHipX - P.Ankle.X;
			P.Hip = FVec2(Rd.StandingHipX, P.Ankle.Z + std::sqrt(std::max(0.0, D * D - Dx * Dx)));
		}
		// Knee: two-link solution, knee forward of the hip-ankle line
		if (!Plane::CircleIntersect(P.Hip, Thigh, P.Ankle, Shank, true, P.Knee))
		{
			P.Knee = Lerp(P.Hip, P.Ankle, Thigh / (Thigh + Shank));   // leg straight (cannot reach): put the knee on the line
		}
		P.KneeAngleRad = std::acos(Clamp((P.Hip - P.Knee).Normalized().Dot((P.Ankle - P.Knee).Normalized()), -1.0, 1.0));

		// Trunk lean: lean forward until the shoulder is at the chosen reach from the grip
		P.Grip = T.GripCentre.SideView();
		const double Trunk = KTrunk.LengthFrac * H;
		const double UpperArm = KUpperArm.LengthFrac * H;
		const double Forearm = KForearm.LengthFrac * H;
		const double HandToCom = KHand.ComFrac * KHand.LengthFrac * H;   // wrist to the hand's CoM, which sits on the grip
		// The grips are wider than the shoulders, so part of the reach is sideways:
		// the side view sees only sqrt(reach^2 - dy^2). Shoulder joints at half
		// the biacromial width, 0.259 H (Winter Fig. 4.1).
		const double ArmSideFrac = [&]()
		{
			const double Dy = T.GripCentre.Y - 0.5 * KShoulderWidthFrac * H;
			const double Reach3D = Rd.ArmReachFraction * (UpperArm + Forearm);
			return std::sqrt(std::max(0.0, Reach3D * Reach3D - Dy * Dy)) / Reach3D;
		}();
		const double Reach = ArmSideFrac * Rd.ArmReachFraction * (UpperArm + Forearm);
		auto ShoulderAt = [&P, Trunk](double Lean) { return P.Hip + FVec2(std::sin(Lean), std::cos(Lean)) * Trunk; };
		auto WristFor = [&P, HandToCom](const FVec2& Sh) { return P.Grip - (P.Grip - Sh).Normalized() * HandToCom; };
		const double Lean = SolveBisect([&](double Lean0)
		{
			const FVec2 Sh = ShoulderAt(Lean0);
			return (WristFor(Sh) - Sh).Length() - Reach;
		}, 0.0, 85.0 * KDegToRad, 1.0e-10);
		P.TrunkLeanRad = Lean;
		P.Shoulder = ShoulderAt(Lean);
		P.Wrist = WristFor(P.Shoulder);
		// Elbow in the side view: both arm segments foreshortened alike by the sideways reach
		if (!Plane::CircleIntersect(P.Shoulder, ArmSideFrac * UpperArm, P.Wrist, ArmSideFrac * Forearm, false, P.Elbow))
		{
			P.Elbow = Lerp(P.Shoulder, P.Wrist, UpperArm / (UpperArm + Forearm));
		}
		P.ElbowAngleRad = std::acos(Clamp((P.Shoulder - P.Elbow).Normalized().Dot((P.Wrist - P.Elbow).Normalized()), -1.0, 1.0));
		P.Head = P.Shoulder + FVec2(std::sin(Lean), std::cos(Lean)) * (KHeadNeck.LengthFrac * H);

		// Sum the segments (limbs twice: both sides share the side-view position)
		const double M = Rd.MassKg;
		FAccum A;
		auto Seg = [&A, M, H](const FSegment& S, const FVec2& Prox, const FVec2& Dist, double Count)
		{
			A.Add(Count * S.MassFrac * M, Lerp(Prox, Dist, S.ComFrac), S.GyrFrac * S.LengthFrac * H);
		};
		Seg(KTrunk, P.Hip, P.Shoulder, 1.0);
		A.Add(KHeadNeck.MassFrac * M, P.Head, KHeadNeck.GyrFrac * KHeadNeck.LengthFrac * H);
		Seg(KThigh, P.Hip, P.Knee, 2.0);
		Seg(KShank, P.Knee, P.Ankle, 2.0);
		Seg(KFoot, P.Ankle, P.Ball + (P.Ball - P.Ankle) * 0.25, 2.0);   // heel-to-toe CoM a little ahead of mid ankle-ball
		Seg(KUpperArm, P.Shoulder, P.Elbow, 2.0);
		Seg(KForearm, P.Elbow, P.Wrist, 2.0);
		A.Add(2.0 * KHand.MassFrac * M, P.Grip, KHand.GyrFrac * KHand.LengthFrac * H);
		P.CoG = A.Mx * (1.0 / A.M);

		// Pitch inertia about the rider's own CoG
		double I = A.OwnI;
		auto Pt = [&I, &P](double Mass, const FVec2& At) { I += Mass * (At - P.CoG).Dot(At - P.CoG); };
		Pt(KTrunk.MassFrac * M, Lerp(P.Hip, P.Shoulder, KTrunk.ComFrac));
		Pt(KHeadNeck.MassFrac * M, P.Head);
		Pt(2.0 * KThigh.MassFrac * M, Lerp(P.Hip, P.Knee, KThigh.ComFrac));
		Pt(2.0 * KShank.MassFrac * M, Lerp(P.Knee, P.Ankle, KShank.ComFrac));
		Pt(2.0 * KFoot.MassFrac * M, Lerp(P.Ankle, P.Ball + (P.Ball - P.Ankle) * 0.25, KFoot.ComFrac));
		Pt(2.0 * KUpperArm.MassFrac * M, Lerp(P.Shoulder, P.Elbow, KUpperArm.ComFrac));
		Pt(2.0 * KForearm.MassFrac * M, Lerp(P.Elbow, P.Wrist, KForearm.ComFrac));
		Pt(2.0 * KHand.MassFrac * M, P.Grip);
		P.IyyKgM2 = I;
		return P;
	}

	FSystemMass CombineWithRider(const FBikeMassProps& Bike, const FRiderPose* Rider)
	{
		FSystemMass S;
		S.MassKg = Bike.TotalKg + (Rider ? Rider->MassKg : 0.0);
		S.CoG = (Bike.CoG * Bike.TotalKg + (Rider ? Rider->CoG * Rider->MassKg : FVec2())) * (1.0 / S.MassKg);
		S.IyyKgM2 = Bike.IyyKgM2 + Bike.TotalKg * (Bike.CoG - S.CoG).Dot(Bike.CoG - S.CoG);
		if (Rider)
		{
			S.IyyKgM2 += Rider->IyyKgM2 + Rider->MassKg * (Rider->CoG - S.CoG).Dot(Rider->CoG - S.CoG);
		}
		return S;
	}

	FSteeringInertia SteeringAxisInertia(const FChassis& C, const std::vector<FMassItem>& Parts, const FBikeMassSpec& Spec, double ForkTravelM)
	{
		FSteeringInertia R;
		const FVec2 U = C.SteeringAxisDir;
		const FVec2 Fwd(std::cos(C.SteeringAxisAngleRad), std::sin(C.SteeringAxisAngleRad));
		double MomentFwd = 0.0;
		for (const FMassItem& I : Parts)
		{
			const bool bFront = I.Body == EMassBody::Steering || I.Body == EMassBody::ForkLower || I.Body == EMassBody::FrontWheel;
			if (!bFront)
			{
				continue;
			}
			const FVec2 X = ItemPositionAt(C, I, ForkTravelM, 0.0);
			const double Perp = (X - C.SteeringAxisPoint).Dot(Fwd);   // distance from the axis in the side view
			double Own;
			if (I.Body == EMassBody::FrontWheel)
			{
				Own = 0.5 * Spec.Wheels.FrontSpinKgM2;                // about a diameter: thin ring, half the spin inertia
			}
			else
			{
				// Box inertia about the axis direction (U lies in the x-z plane)
				const double Ixx = I.MassKg * (Square(I.SizeM.Y) + Square(I.SizeM.Z)) / 12.0;
				const double Izz = I.MassKg * (Square(I.SizeM.X) + Square(I.SizeM.Y)) / 12.0;
				Own = Ixx * U.X * U.X + Izz * U.Z * U.Z;
			}
			const double Add = Own + I.MassKg * Perp * Perp;
			R.MassKg += I.MassKg;
			R.AxisInertiaKgM2 += Add;
			MomentFwd += I.MassKg * Perp;
			if (I.Body == EMassBody::Steering)
			{
				R.SteeringOnlyKgM2 += Add;
			}
		}
		R.CoGOffsetFromAxisM = R.MassKg > 0.0 ? MomentFwd / R.MassKg : 0.0;
		return R;
	}
}

// ---------------------------------------------------------------------------
// Bench
// ---------------------------------------------------------------------------

DABIKE_BENCH(ChassisMass, "mass", "parts list, sprung/unsprung split, CoG, weight distribution, rider seated and standing, inertias")
{
	using namespace DaBike;
	using namespace DaBike::Chassis;
	auto Mm = [](double M) { return M / KMmToM; };
	auto Deg = [](double R) { return R / KDegToRad; };

	const FChassisSpec Spec;
	const FChassis C = BuildChassis(Spec);
	const FBikeMassSpec MS;
	const std::vector<FMassItem> Parts = ReferenceBikeParts(C, MS);

	B.Section("parts list (frame coords at full extension, mm)");
	B.Printf("  %-58s %-17s %6s  %7s %7s", "part", "body", "kg", "x", "z");
	for (const FMassItem& I : Parts)
	{
		B.Printf("  %-58.58s %-17s %6.2f  %7.0f %7.0f", I.Name, MassBodyName(I.Body), I.MassKg, Mm(I.CoG.X), Mm(I.CoG.Z));
	}
	const double Remainder = Parts.back().MassKg;   // ReferenceBikeParts closes the list with the remainder line

	const double Fs = Spec.GeometryPoseForkTravelM;
	const double Rs = Spec.GeometryPoseRearTravelM;
	const FBikeMassProps M = ComputeBikeMass(C, Parts, Fs, Rs);
	B.Section("bodies at static sag");
	B.Printf("  %-18s %7s  %8s %8s  %8s", "body", "kg", "x mm", "z mm", "Iyy kg m2");
	for (int K = 0; K < static_cast<int>(EMassBody::Count); ++K)
	{
		const FBodyMass& Bd = M.Bodies[K];
		B.Printf("  %-18s %7.2f  %8.0f %8.0f  %8.3f", MassBodyName(static_cast<EMassBody>(K)), Bd.MassKg, Mm(Bd.CoG.X), Mm(Bd.CoG.Z), Bd.IyyKgM2);
	}
	B.Printf("  sprung %.1f kg, unsprung front %.1f kg, unsprung rear %.1f kg", M.SprungKg, M.UnsprungFrontKg, M.UnsprungRearKg);

	const FGroundPose G = PlaceOnGround(C, Fs, Rs);
	const FVec2 CoGg = FrameToGround(G, M.CoG);
	const double FrontShare = (CoGg.X - G.RearContactX) / G.WheelbaseM;
	B.Printf("  bike CoG (frame) (%.0f, %.0f) mm; on the ground: %.0f mm high, %.0f mm ahead of the rear contact", Mm(M.CoG.X), Mm(M.CoG.Z), Mm(CoGg.Z), Mm(CoGg.X - G.RearContactX));
	B.Printf("  weight on the front wheel %.1f %%, rear %.1f %%;  pitch inertia (frozen) %.1f kg m^2, radius of gyration %.0f mm",
		100.0 * FrontShare, 100.0 * (1.0 - FrontShare), M.IyyKgM2, Mm(std::sqrt(M.IyyKgM2 / M.TotalKg)));
	B.Check("total wet mass", M.TotalKg, 107.0 - 1.0e-9, 107.0 + 1.0e-9, "kg", "[manual] 107 kg");
	B.Check("unlisted remainder", Remainder, 0.0, 5.0, "kg", "the parts list must account for nearly everything");
	B.Check("front share of the weight, bike alone", 100.0 * FrontShare, 46.0, 51.0, "%", "[manual, Honda] CRF250R 48.6 % front with a full tank (Honda Italy press kit)");
	B.Check("CoG height, bike alone", Mm(CoGg.Z), 500.0, 650.0, "mm", "[typical, confirm] ~0.6 m (BikeEngineering 3.6); pivot 0.49 m, seat 0.98 m");

	B.Section("rider (Winter 2009 segment model), frame coords mm");
	const FRiderSpec Rd;
	for (int K = 0; K < 2; ++K)
	{
		const ERiderPosture Pst = K == 0 ? ERiderPosture::Seated : ERiderPosture::Standing;
		const FRiderPose R = PoseRider(C, Rd, Pst);
		B.Printf("  %s: hip (%.0f, %.0f) knee (%.0f, %.0f) ankle (%.0f, %.0f) shoulder (%.0f, %.0f) elbow (%.0f, %.0f) head (%.0f, %.0f)",
			K == 0 ? "seated  " : "standing", Mm(R.Hip.X), Mm(R.Hip.Z), Mm(R.Knee.X), Mm(R.Knee.Z), Mm(R.Ankle.X), Mm(R.Ankle.Z),
			Mm(R.Shoulder.X), Mm(R.Shoulder.Z), Mm(R.Elbow.X), Mm(R.Elbow.Z), Mm(R.Head.X), Mm(R.Head.Z));
		B.Printf("            trunk lean %.0f deg, knee %.0f deg, elbow %.0f deg; CoG (%.0f, %.0f) mm, %.0f mm above the ground at static sag; Iyy %.1f kg m^2",
			Deg(R.TrunkLeanRad), Deg(R.KneeAngleRad), Deg(R.ElbowAngleRad), Mm(R.CoG.X), Mm(R.CoG.Z), Mm(FrameToGround(G, R.CoG).Z), R.IyyKgM2);
	}
	const FRiderPose Seated = PoseRider(C, Rd, ERiderPosture::Seated);
	const FRiderPose Standing = PoseRider(C, Rd, ERiderPosture::Standing);
	B.Check("Winter segment masses sum to the body", MassDetail::KTrunk.MassFrac + MassDetail::KHeadNeck.MassFrac
		+ 2.0 * (MassDetail::KThigh.MassFrac + MassDetail::KShank.MassFrac + MassDetail::KFoot.MassFrac + MassDetail::KUpperArm.MassFrac + MassDetail::KForearm.MassFrac + MassDetail::KHand.MassFrac),
		1.0 - 1.0e-9, 1.0 + 1.0e-9, "", "[literature] Winter Table 4.1");
	B.Check("standing raises the rider's CoG", Mm(Standing.CoG.Z - Seated.CoG.Z), 150.0, 400.0, "mm", "[typical, confirm] ~0.3 m (BikeEngineering 3.6)");

	B.Section("bike + rider at race sag (fork 61 mm, rear 89 mm: the sag bench at the manual's settings)");
	for (int K = 0; K < 2; ++K)
	{
		const FRiderPose& R = K == 0 ? Seated : Standing;
		const FBikeMassProps MR = ComputeBikeMass(C, Parts, 0.061, 0.089);
		const FSystemMass Sy = CombineWithRider(MR, &R);
		const FGroundPose GR = PlaceOnGround(C, 0.061, 0.089);
		const FVec2 Cg = FrameToGround(GR, Sy.CoG);
		B.Printf("  %s: %.1f kg, CoG %.0f mm high, front share %.1f %%, pitch inertia %.1f kg m^2", K == 0 ? "seated  " : "standing",
			Sy.MassKg, Mm(Cg.Z), 100.0 * (Cg.X - GR.RearContactX) / GR.WheelbaseM, Sy.IyyKgM2);
	}

	B.Section("front assembly about the steering axis (static sag)");
	const FSteeringInertia SI = SteeringAxisInertia(C, Parts, MS, Fs);
	B.Printf("  steering + fork lowers + front wheel: %.1f kg, inertia about the axis %.3f kg m^2 (clamps/bars/uppers alone %.3f); CoG %.0f mm ahead of the axis",
		SI.MassKg, SI.AxisInertiaKgM2, SI.SteeringOnlyKgM2, Mm(SI.CoGOffsetFromAxisM));
	B.Check("front assembly CoG ahead of the steering axis", Mm(SI.CoGOffsetFromAxisM), 0.0, Mm(C.TotalOffsetM), "mm",
		"between the axis and the axle: the wheel is offset, the bars sit near the axis");
}
