// RiderBody.cpp — builds the rider's skeleton from de Leva (1996) and the
// joint table (ranges of motion, strength). Engine-free.
//
// Sources for every number are in docs/bike/Rider.md section 2; the short tag
// beside each value says which.

#include "Bike/Rider/RiderBody.h"

#include "Bike/Common/BikeCommon.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Rider
{
	namespace BodyDetail
	{
		// Reference man of de Leva (1996): the lengths in Table 4 are his.
		inline constexpr double KRefStatureMm = 1741.0;
		inline constexpr double KRefMassKg = 73.0;

		enum ERow : int { RowHead, RowUPT, RowMPT, RowLPT, RowUpperArm, RowForearm, RowHand, RowThigh, RowShank, RowFoot, RowTrunk };

		double Deg(double D) { return D * DaBike::KDegToRad; }

		FStrength Hill(double IsoNm, double OmegaMax, const char* Source)
		{
			FStrength S;
			S.IsoNm = IsoNm;
			S.OmegaMaxRadS = OmegaMax;
			S.Source = Source;
			return S;
		}

		/** Anderson, Madigan & Nussbaum 2007, Table 3, young men: C1 is per (m g h). */
		FStrength Anderson(double MGH, double C1, double C2, double C3, double C4, double C5, double C6)
		{
			FStrength S;
			S.IsoNm = C1 * MGH;
			S.C2 = C2;
			S.C3 = C3;
			S.C4 = C4;
			S.C5 = C5;
			S.C6 = C6;
			S.Source = "Anderson 2007 Table 3 [measured]";
			return S;
		}

		FJointAxis Axis(const char* Pos, const char* Neg, double Sign, double LoDeg, double HiDeg,
			const FStrength& TPos, const FStrength& TNeg, const char* RomSource)
		{
			FJointAxis A;
			A.PosName = Pos;
			A.NegName = Neg;
			A.Sign = Sign;
			A.RomLoRad = Deg(LoDeg);
			A.RomHiRad = Deg(HiDeg);
			A.Pos = TPos;
			A.Neg = TNeg;
			A.RomSource = RomSource;
			return A;
		}

		/** Adds a gear item's mass to a segment: new mass, CoM and inertia about the new CoM. */
		void AddMass(FBodyDef& Def, double Mass, const FVec3& Com, const FMat3& InertiaAtOwnCom)
		{
			const double M0 = Def.Mass;
			const double M1 = M0 + Mass;
			const FVec3 C1 = (Def.Com * M0 + Com * Mass) / M1;
			Def.InertiaCom = Def.InertiaCom + PointMassInertia(M0, Def.Com - C1)
				+ InertiaAtOwnCom + PointMassInertia(Mass, Com - C1);
			Def.Mass = M1;
			Def.Com = C1;
		}
	}

	const std::array<FSegmentRow, 11>& DeLevaMale()
	{
		// de Leva P. (1996) J Biomech 29(9):1223-1230, Table 4, males.
		// Columns: length mm, mass %, CoM % from the origin endpoint, radii of
		// gyration % of length about the sagittal, transverse, longitudinal axes.
		static const std::array<FSegmentRow, 11> Rows = { {
			{ "head",       "VERT-CERV", 242.9,  6.94, 50.02, 30.3, 31.5, 26.1 },
			{ "upper trunk","CERV-XYPH", 242.1, 15.96, 50.66, 50.5, 32.0, 46.5 },
			{ "mid trunk",  "XYPH-OMPH", 215.5, 16.33, 45.02, 48.2, 38.3, 46.8 },
			{ "lower trunk","OMPH-MIDH", 145.7, 11.17, 61.15, 61.5, 55.1, 58.7 },
			{ "upper arm",  "SJC-EJC",   281.7,  2.71, 57.72, 28.5, 26.9, 15.8 },
			{ "forearm",    "EJC-WJC",   268.9,  1.62, 45.74, 27.6, 26.5, 12.1 },
			{ "hand",       "WJC-MET3",   86.2,  0.61, 79.00, 62.8, 51.3, 40.1 },
			{ "thigh",      "HJC-KJC",   422.2, 14.16, 40.95, 32.9, 32.9, 14.9 },
			{ "shank",      "KJC-LMAL",  434.0,  4.33, 44.59, 25.5, 24.9, 10.3 },
			{ "foot",       "HEEL-TTIP", 258.1,  1.37, 44.15, 25.7, 24.5, 12.4 },
			{ "trunk",      "CERV-MIDH", 603.3, 43.46, 51.38, 32.8, 30.6, 16.9 },   // whole trunk, cross-check only
		} };
		return Rows;
	}

	const char* SegName(ESeg S)
	{
		static const char* Names[KNumSeg] = {
			"pelvis", "abdomen", "thorax", "head",
			"upper arm L", "forearm L", "hand L", "upper arm R", "forearm R", "hand R",
			"thigh L", "shank L", "foot L", "thigh R", "shank R", "foot R" };
		return Names[Idx(S)];
	}

	ESide SideOf(ESeg S)
	{
		switch (S)
		{
		case ESeg::UpperArmR: case ESeg::ForearmR: case ESeg::HandR:
		case ESeg::ThighR: case ESeg::ShankR: case ESeg::FootR:
			return ESide::Right;
		default:
			return ESide::Left;
		}
	}

	std::vector<FGearItem> FRiderSpec::DefaultGear(double StatureM)
	{
		// Positions are given for the 1.741 m reference man and scale with stature.
		// Masses: docs/bike/Rider.md section 2.3 (sources beside each item).
		const double S = StatureM / (BodyDetail::KRefStatureMm * 1.0e-3);
		const auto P = [S](double X, double Y, double Z) { return FVec3{ X * S, Y * S, Z * S }; };
		std::vector<FGearItem> G;
		// Helmet: Fox V3 RS size M, 1270 g (size table, foxracing.com) [catalogue]
		G.push_back({ "helmet",          ESeg::Head,      1.27, P(0.010, 0, 0.137), { 0.13, 0.13, 0.12 }, "Fox V3 RS M [catalogue]; gyration: 16 cm thin shell [derived]" });
		// Goggles: 100% Armega, 199 g (BikeRadar 2024) [measured]
		G.push_back({ "goggles",         ESeg::Head,      0.20, P(0.100, 0, 0.130), { 0.06, 0.03, 0.06 }, "100% Armega [measured]" });
		// Neck brace: Leatt GPX 5.5, ~790 g (retailers) [secondary]
		G.push_back({ "neck brace",      ESeg::Thorax,    0.79, P(-0.010, 0, 0.215), { 0.12, 0.12, 0.15 }, "Leatt GPX 5.5 [secondary]" });
		// Chest protector: Leatt 4.5 Evo, 1.05 kg (chromeburner listing) [catalogue]
		G.push_back({ "chest protector", ESeg::Thorax,    1.05, P(0.000, 0, 0.120), { 0.14, 0.12, 0.13 }, "Leatt 4.5 Evo [catalogue]" });
		// Jersey: Leatt 5.5 UltraWeld L, ~180 g [secondary]
		G.push_back({ "jersey",          ESeg::Thorax,    0.18, P(0.000, 0, 0.100), { 0.13, 0.11, 0.12 }, "Leatt 5.5 UltraWeld [secondary]" });
		// Pants: Leatt 5.5 I.K.S. size L, 660 g (motostorm listing) [catalogue], split seat / legs
		G.push_back({ "pants (seat)",    ESeg::Pelvis,    0.26, P(0.000, 0, 0.020), { 0.10, 0.08, 0.10 }, "Leatt 5.5 IKS [catalogue]" });
		G.push_back({ "pants (leg L)",   ESeg::ThighL,    0.20, P(0.000, 0, -0.200), { 0.12, 0.12, 0.05 }, "Leatt 5.5 IKS [catalogue]" });
		G.push_back({ "pants (leg R)",   ESeg::ThighR,    0.20, P(0.000, 0, -0.200), { 0.12, 0.12, 0.05 }, "Leatt 5.5 IKS [catalogue]" });
		// Gloves: no MX glove mass found; Fox Defend Race MTB glove 52 g a pair (MBR 2023) [typical, confirm]
		G.push_back({ "glove L",         ESeg::HandL,     0.03, P(0.000, 0, -0.060), { 0.03, 0.03, 0.02 }, "[typical, confirm]" });
		G.push_back({ "glove R",         ESeg::HandR,     0.03, P(0.000, 0, -0.060), { 0.03, 0.03, 0.02 }, "[typical, confirm]" });
		// Knee braces: Asterisk Carbon Cell 1, 454 g each (Keefer, PulpMX 2019) [measured]; half above, half below the joint
		G.push_back({ "knee brace L (thigh)", ESeg::ThighL, 0.227, P(0, 0, -0.390), { 0.05, 0.05, 0.04 }, "Asterisk Carbon Cell 1 [measured]" });
		G.push_back({ "knee brace L (shank)", ESeg::ShankL, 0.227, P(0, 0, -0.060), { 0.05, 0.05, 0.04 }, "Asterisk Carbon Cell 1 [measured]" });
		G.push_back({ "knee brace R (thigh)", ESeg::ThighR, 0.227, P(0, 0, -0.390), { 0.05, 0.05, 0.04 }, "Asterisk Carbon Cell 1 [measured]" });
		G.push_back({ "knee brace R (shank)", ESeg::ShankR, 0.227, P(0, 0, -0.060), { 0.05, 0.05, 0.04 }, "Asterisk Carbon Cell 1 [measured]" });
		// Boots: Alpinestars Tech 10 US 10, 1950-2025 g each (RIDE Adventures 2022; MXstore AU) [measured];
		// 2.0 kg each, split foot / shaft by volume [typical, confirm]
		G.push_back({ "boot L (foot)",   ESeg::FootL,     1.20, P(0.040, 0, -0.030), { 0.04, 0.09, 0.09 }, "Alpinestars Tech 10 [measured]" });
		G.push_back({ "boot L (shaft)",  ESeg::ShankL,    0.80, P(0.000, 0, -0.300), { 0.08, 0.08, 0.05 }, "Alpinestars Tech 10 [measured]" });
		G.push_back({ "boot R (foot)",   ESeg::FootR,     1.20, P(0.040, 0, -0.030), { 0.04, 0.09, 0.09 }, "Alpinestars Tech 10 [measured]" });
		G.push_back({ "boot R (shaft)",  ESeg::ShankR,    0.80, P(0.000, 0, -0.300), { 0.08, 0.08, 0.05 }, "Alpinestars Tech 10 [measured]" });
		return G;
	}

	FRiderModel BuildRider(const FRiderSpec& InSpec)
	{
		using namespace BodyDetail;
		FRiderModel Out;
		Out.Spec = InSpec;
		if (Out.Spec.Gear.empty())
		{
			Out.Spec.Gear = FRiderSpec::DefaultGear(InSpec.StatureM);
		}
		const FRiderSpec& Spec = Out.Spec;
		const auto& Rows = DeLevaMale();
		const double SL = Spec.StatureM / (KRefStatureMm * 1.0e-3);   // length scale
		const double SM = Spec.BodyMassKg / KRefMassKg;               // mass scale
		const auto Len = [&](int Row) { return Rows[Row].LengthMm * 1.0e-3 * SL; };
		const auto Mass = [&](int Row) { return Rows[Row].MassPct * 0.01 * Spec.BodyMassKg; };
		(void)SM;

		// ---- Vertical layout of the reference pose (z up from the boot sole) ----
		const double HAnkle = Spec.AnkleHeightFrac * Spec.StatureM;
		const double ZAnkle = Spec.BootSoleM + HAnkle;
		const double ZKnee = ZAnkle + Len(RowShank);
		const double ZHip = ZKnee + Len(RowThigh);
		// de Leva's trunk and head lengths are straight-line distances between
		// landmarks that are not on one vertical line (cervicale is behind the
		// neck); stacked vertically they overshoot the stature by 1.7 %. Their
		// vertical spacing is scaled so the vertex lands at the stature. [derived]
		const double TrunkHeadLen = Len(RowLPT) + Len(RowMPT) + Len(RowUPT) + Len(RowHead);
		const double KV = (Spec.StatureM - HAnkle - Len(RowShank) - Len(RowThigh)) / TrunkHeadLen;
		const double ZOmph = ZHip + Len(RowLPT) * KV;
		const double ZXyph = ZOmph + Len(RowMPT) * KV;
		const double ZCerv = ZXyph + Len(RowUPT) * KV;
		const double ZShoulder = Spec.BootSoleM + Spec.ShoulderHeightFrac * Spec.StatureM;
		const double HipHalf = 0.5 * Spec.HipWidthFrac * Spec.StatureM;
		const double ShoulderHalf = 0.5 * Spec.ShoulderWidthFrac * Spec.StatureM;
		const double FootLen = Len(RowFoot);
		const double HeelBehind = Spec.HeelBehindAnkleFrac * FootLen;
		Out.FootLengthM = FootLen;
		Out.HipHeightM = ZHip;

		// ---- Segment inertias: I = m (r L)^2 about the three anatomical axes ----
		const auto SegmentInertia = [&](int Row, bool bFoot)
		{
			const FSegmentRow& R = Rows[Row];
			const double M = Mass(Row);
			const double L = Len(Row);
			const double Is = M * Square(R.RSagPct * 0.01 * L);     // about anteroposterior (x)
			const double It = M * Square(R.RTransPct * 0.01 * L);   // about mediolateral (y)
			const double Il = M * Square(R.RLongPct * 0.01 * L);    // about the long axis
			// The foot's long axis is x; its sagittal axis is vertical.
			return bFoot ? FMat3::Diagonal(Il, It, Is) : FMat3::Diagonal(Is, It, Il);
		};

		const auto MakeSeg = [&](ESeg Seg, int Row, ESeg Parent, EJointType Joint, const FVec3& JointPos, const FVec3& Com)
		{
			FBodyDef D;
			D.Name = SegName(Seg);
			D.Parent = Parent == ESeg::Count ? -1 : Idx(Parent);
			D.Joint = Joint;
			D.JointPosInParent = JointPos;
			D.Mass = Mass(Row);
			D.Com = Com;
			D.InertiaCom = SegmentInertia(Row, Row == RowFoot);
			Out.SegLengthM[Idx(Seg)] = Len(Row);
			return D;
		};

		std::vector<FBodyDef>& B = Out.Body.Bodies;
		B.resize(KNumSeg);
		const double Up = 1.0;
		// Trunk and head: CoM positions measured down from the upper endpoint, so
		// the distance above the lower (joint) endpoint is (1 - CoM%) of the length.
		B[Idx(ESeg::Pelvis)] = MakeSeg(ESeg::Pelvis, RowLPT, ESeg::Count, EJointType::Free, {},
			{ 0, 0, Up * (1.0 - Rows[RowLPT].ComPct * 0.01) * Len(RowLPT) * KV });
		B[Idx(ESeg::Abdomen)] = MakeSeg(ESeg::Abdomen, RowMPT, ESeg::Pelvis, EJointType::Ball, { 0, 0, ZOmph - ZHip },
			{ 0, 0, (1.0 - Rows[RowMPT].ComPct * 0.01) * Len(RowMPT) * KV });
		B[Idx(ESeg::Thorax)] = MakeSeg(ESeg::Thorax, RowUPT, ESeg::Abdomen, EJointType::Ball, { 0, 0, ZXyph - ZOmph },
			{ 0, 0, (1.0 - Rows[RowUPT].ComPct * 0.01) * Len(RowUPT) * KV });
		B[Idx(ESeg::Head)] = MakeSeg(ESeg::Head, RowHead, ESeg::Thorax, EJointType::Ball, { 0, 0, ZCerv - ZXyph },
			{ 0, 0, (1.0 - Rows[RowHead].ComPct * 0.01) * Len(RowHead) * KV });

		for (int Side = 0; Side < 2; ++Side)
		{
			const double Y = Side == 0 ? 1.0 : -1.0;   // left is +y
			const ESeg Ua = Side == 0 ? ESeg::UpperArmL : ESeg::UpperArmR;
			const ESeg Fa = Side == 0 ? ESeg::ForearmL : ESeg::ForearmR;
			const ESeg Ha = Side == 0 ? ESeg::HandL : ESeg::HandR;
			const ESeg Th = Side == 0 ? ESeg::ThighL : ESeg::ThighR;
			const ESeg Sh = Side == 0 ? ESeg::ShankL : ESeg::ShankR;
			const ESeg Ft = Side == 0 ? ESeg::FootL : ESeg::FootR;

			B[Idx(Ua)] = MakeSeg(Ua, RowUpperArm, ESeg::Thorax, EJointType::Ball, { 0, Y * ShoulderHalf, ZShoulder - ZXyph },
				{ 0, 0, -Rows[RowUpperArm].ComPct * 0.01 * Len(RowUpperArm) });
			B[Idx(Fa)] = MakeSeg(Fa, RowForearm, Ua, EJointType::Revolute, { 0, 0, -Len(RowUpperArm) },
				{ 0, 0, -Rows[RowForearm].ComPct * 0.01 * Len(RowForearm) });
			B[Idx(Fa)].Axis = { 0, -1, 0 };   // elbow flexion positive
			B[Idx(Ha)] = MakeSeg(Ha, RowHand, Fa, EJointType::Ball, { 0, 0, -Len(RowForearm) },
				{ 0, 0, -Rows[RowHand].ComPct * 0.01 * Len(RowHand) });

			B[Idx(Th)] = MakeSeg(Th, RowThigh, ESeg::Pelvis, EJointType::Ball, { 0, Y * HipHalf, 0 },
				{ 0, 0, -Rows[RowThigh].ComPct * 0.01 * Len(RowThigh) });
			B[Idx(Sh)] = MakeSeg(Sh, RowShank, Th, EJointType::Revolute, { 0, 0, -Len(RowThigh) },
				{ 0, 0, -Rows[RowShank].ComPct * 0.01 * Len(RowShank) });
			B[Idx(Sh)].Axis = { 0, 1, 0 };    // knee flexion positive
			// Foot: CoM along the heel-toe line at de Leva's %, half-way up the ankle height. [derived]
			B[Idx(Ft)] = MakeSeg(Ft, RowFoot, Sh, EJointType::Ball, { 0, 0, -Len(RowShank) },
				{ -HeelBehind + Rows[RowFoot].ComPct * 0.01 * FootLen, 0, -0.5 * HAnkle });
		}

		double BodyMass = 0.0;
		for (const FBodyDef& D : B)
		{
			BodyMass += D.Mass;
		}
		Out.BodyMassKg = BodyMass;

		// ---- Gear ----
		double GearMass = 0.0;
		for (const FGearItem& G : Spec.Gear)
		{
			const FVec3 K = G.RadiusOfGyrationM;
			BodyDetail::AddMass(B[Idx(G.Segment)], G.MassKg, G.ComInSegment,
				FMat3::Diagonal(G.MassKg * K.X * K.X, G.MassKg * K.Y * K.Y, G.MassKg * K.Z * K.Z));
			GearMass += G.MassKg;
		}
		Out.GearMassKg = GearMass;
		Out.TotalMassKg = BodyMass + GearMass;
		Out.Body.Finalize();

		// Distal inertia of each joint, reference pose (all frames world-aligned).
		{
			FVec3 Origin[KNumSeg];
			for (int I = 0; I < KNumSeg; ++I)
			{
				Origin[I] = B[I].Parent < 0 ? FVec3{} : Origin[B[I].Parent] + B[I].JointPosInParent;
			}
			for (int J = 1; J < KNumSeg; ++J)
			{
				FMat3 Sum;
				for (int K = J; K < KNumSeg; ++K)
				{
					int A = K;
					while (A > J)
					{
						A = B[A].Parent;
					}
					if (A != J)
					{
						continue;
					}
					Sum = Sum + B[K].InertiaCom + PointMassInertia(B[K].Mass, Origin[K] + B[K].Com - Origin[J]);
				}
				Out.DistalInertia[J][0] = Sum.M[1][1];
				Out.DistalInertia[J][1] = Sum.M[0][0];
				Out.DistalInertia[J][2] = Sum.M[2][2];
				const int Par = B[J].Parent;
				const FMat3 Child = B[J].InertiaCom + PointMassInertia(B[J].Mass, B[J].Com);
				const FMat3 Parent = B[Par].InertiaCom + PointMassInertia(B[Par].Mass, Origin[Par] + B[Par].Com - Origin[J]);
				Out.LocalInertia[J][0] = std::fmin(Child.M[1][1], Parent.M[1][1]);
				Out.LocalInertia[J][1] = std::fmin(Child.M[0][0], Parent.M[0][0]);
				Out.LocalInertia[J][2] = std::fmin(Child.M[2][2], Parent.M[2][2]);
			}
		}

		// ---- Joints: anatomical axes, ranges (deg) and strength ----
		// Ball joints decompose child->parent rotation as Euler Y (mediolateral),
		// X (anteroposterior), Z (long axis); Sign turns each into the anatomical
		// convention. Ranges and strengths: Rider.md 2.4 and 2.5.
		const double MGH = Spec.BodyMassKg * DaBike::KGravity * Spec.StatureM;   // Anderson's normaliser
		const char* Typical = "[typical, confirm]";
		for (int Side = 0; Side < 2; ++Side)
		{
			const double L = Side == 0 ? 1.0 : -1.0;   // +1 left, -1 right
			const ESeg Ua = Side == 0 ? ESeg::UpperArmL : ESeg::UpperArmR;
			const ESeg Fa = Side == 0 ? ESeg::ForearmL : ESeg::ForearmR;
			const ESeg Ha = Side == 0 ? ESeg::HandL : ESeg::HandR;
			const ESeg Th = Side == 0 ? ESeg::ThighL : ESeg::ThighR;
			const ESeg Sh = Side == 0 ? ESeg::ShankL : ESeg::ShankR;
			const ESeg Ft = Side == 0 ? ESeg::FootL : ESeg::FootR;

			FJointSpec& Shoulder = Out.Joints[Idx(Ua)];
			Shoulder.Name = Side == 0 ? "shoulder L" : "shoulder R";
			Shoulder.NumAxes = 3;
			Shoulder.Param = EJointParam::SwingTwist;
			Shoulder.Axis[0] = Axis("flexion", "extension", -1.0, -61.5, 168.8,
				Hill(65.0, 15.0, Typical), Hill(85.0, 15.0, Typical),
				"Soucie 2011 flexion; NASA-STD-3000 5-95th mid extension");
			Shoulder.Axis[1] = Axis("abduction", "adduction", L, -30.0, 181.0,
				Hill(60.0, 15.0, "Harbo 2012 isometric [measured]"), Hill(77.0, 15.0, "Harbo 2012 isokinetic 60 deg/s [measured]"),
				"NASA-STD-3000 5-95th mid abduction; adduction [typical, confirm]");
			Shoulder.Axis[2] = Axis("internal rotation", "external rotation", -L, -71.5, 108.6,
				Hill(50.0, 15.0, Typical), Hill(35.0, 15.0, Typical),
				"NASA-STD-3000 5-95th mid");

			FJointSpec& Elbow = Out.Joints[Idx(Fa)];
			Elbow.Name = Side == 0 ? "elbow L" : "elbow R";
			Elbow.NumAxes = 1;
			Elbow.Axis[0] = Axis("flexion", "extension", 1.0, -0.8, 144.6,
				Hill(50.0, 15.0, "Harbo 2012 isometric [measured]"), Hill(43.0, 15.0, "Harbo 2012 isokinetic 60 deg/s [measured]"),
				"Soucie 2011");

			FJointSpec& Wrist = Out.Joints[Idx(Ha)];
			Wrist.Name = Side == 0 ? "wrist L" : "wrist R";
			Wrist.NumAxes = 3;
			Wrist.Axis[0] = Axis("flexion", "extension", -1.0, -59.1, 78.2,
				Hill(25.0, 20.0, "Harbo 2012 isometric [measured]"), Hill(11.0, 20.0, "Harbo 2012 isokinetic 90 deg/s [measured]"),
				"NASA-STD-3000 5-95th mid");
			Wrist.Axis[1] = Axis("radial deviation", "ulnar deviation", L, -33.3, 26.8,
				Hill(12.0, 20.0, Typical), Hill(12.0, 20.0, Typical), "NASA-STD-3000 5-95th mid");
			// Forearm rotation lumped at the wrist, measured from neutral (thumb up): 85 deg
			// of pronation away from the anatomical position (palm forward).
			Wrist.Neutral = FQuatD::AxisAngle({ 0, 0, 1 }, -L * Deg(85.0));
			Wrist.Axis[2] = Axis("pronation", "supination", -L, -85.0, 76.9,
				Hill(7.7, 20.0, "Askew 1987: pronation 86 % of supination [measured ratio, typical magnitude]"),
				Hill(9.0, 20.0, Typical), "Soucie 2011 (from neutral)");

			FJointSpec& Hip = Out.Joints[Idx(Th)];
			Hip.Name = Side == 0 ? "hip L" : "hip R";
			Hip.NumAxes = 3;
			Hip.Axis[0] = Axis("flexion", "extension", -1.0, -17.4, 130.4,
				Anderson(MGH, 0.113, 0.738, -0.214, 2.095, 4.267, 0.218),
				Anderson(MGH, 0.161, 0.958, 0.932, 1.578, 3.190, 0.242), "Soucie 2011");
			Hip.Axis[1] = Axis("abduction", "adduction", L, -25.6, 40.5,
				Hill(120.0, 10.0, Typical), Hill(130.0, 10.0, Typical), "Boone & Azen 1979 (active)");
			Hip.Axis[2] = Axis("internal rotation", "external rotation", -L, -44.2, 44.4,
				Hill(50.0, 10.0, Typical), Hill(60.0, 10.0, Typical), "Boone & Azen 1979 (active)");

			FJointSpec& Knee = Out.Joints[Idx(Sh)];
			Knee.Name = Side == 0 ? "knee L" : "knee R";
			Knee.NumAxes = 1;
			Knee.Axis[0] = Axis("flexion", "extension", 1.0, -1.0, 137.7,
				Anderson(MGH, 0.087, 0.869, 0.522, 2.008, 5.233, 0.304),
				Anderson(MGH, 0.163, 1.258, 1.133, 1.517, 3.952, 0.095), "Soucie 2011");

			// Ankle: bare range first (Soucie; Boone & Azen), then the boot's stops.
			FJointSpec& Ankle = Out.Joints[Idx(Ft)];
			Ankle.Name = Side == 0 ? "ankle L" : "ankle R";
			Ankle.NumAxes = 3;
			Ankle.Axis[0] = Axis("dorsiflexion", "plantarflexion", -1.0, -54.6, 12.7,
				Anderson(MGH, 0.033, 1.510, -0.187, 0.699, 1.940, 0.828),
				Anderson(MGH, 0.095, 1.391, 0.408, 0.987, 3.558, 0.295), "Soucie 2011");
			Ankle.Axis[1] = Axis("inversion", "eversion", -L, -19.2, 36.2,
				Hill(30.0, 10.0, Typical), Hill(25.0, 10.0, Typical), "Boone & Azen 1979 (active)");
			Ankle.Axis[2] = Axis("internal rotation", "external rotation", -L, -15.0, 15.0,
				Hill(20.0, 10.0, Typical), Hill(20.0, 10.0, Typical), Typical);
			if (Spec.BootSoleM > 0.0)
			{
				FJointAxis& A0 = Ankle.Axis[0];
				A0.RomHiRad = std::fmin(A0.RomHiRad, Deg(Spec.BootDorsiflexionDeg));
				A0.RomLoRad = std::fmax(A0.RomLoRad, -Deg(Spec.BootPlantarflexionDeg));
				FJointAxis& A1 = Ankle.Axis[1];
				A1.RomHiRad = std::fmin(A1.RomHiRad, Deg(Spec.BootInversionEversionDeg));
				A1.RomLoRad = std::fmax(A1.RomLoRad, -Deg(Spec.BootInversionEversionDeg));
			}
		}
		// The two spine joints are in series: each carries the whole upper body's
		// moment, so each gets the full trunk strength. The range is the lumbar
		// (Troke 2005, young) plus thoracic (Pan 2018) total, split evenly. [derived]
		const FStrength TrunkExt = Hill(241.0, 8.0, "Anders 2026 isometric upright, men [measured]");
		const FStrength TrunkFlex = Hill(169.0, 8.0, "0.7 x extension (Smidt 1983) [secondary]");
		const char* SpineRom = "Troke 2005 + Pan 2018, split over two joints [derived]";
		FJointSpec& Lumbar = Out.Joints[Idx(ESeg::Abdomen)];
		Lumbar.Name = "lower lumbar";
		Lumbar.NumAxes = 3;
		Lumbar.Axis[0] = Axis("flexion", "extension", 1.0, -21.0, 47.0, TrunkFlex, TrunkExt, SpineRom);
		Lumbar.Axis[1] = Axis("lateral bend L", "lateral bend R", -1.0, -20.5, 20.5, Hill(150.0, 8.0, Typical), Hill(150.0, 8.0, Typical), SpineRom);
		Lumbar.Axis[2] = Axis("rotation L", "rotation R", 1.0, -13.5, 13.5, Hill(70.0, 8.0, Typical), Hill(70.0, 8.0, Typical), SpineRom);

		FJointSpec& Thoracic = Out.Joints[Idx(ESeg::Thorax)];
		Thoracic.Name = "thoracolumbar";
		Thoracic.NumAxes = 3;
		Thoracic.Axis[0] = Lumbar.Axis[0];
		Thoracic.Axis[1] = Lumbar.Axis[1];
		Thoracic.Axis[2] = Lumbar.Axis[2];

		// Neck: 38 CFR 4.71a normal cervical range; Vasavada, Li & Delp 2001 strength.
		const char* NeckRom = "38 CFR 4.71a normal cervical range";
		FJointSpec& Neck = Out.Joints[Idx(ESeg::Head)];
		Neck.Name = "neck";
		Neck.NumAxes = 3;
		Neck.Axis[0] = Axis("flexion", "extension", 1.0, -45.0, 45.0,
			Hill(30.0, 8.0, "Vasavada 2001 [measured]"), Hill(52.0, 8.0, "Vasavada 2001 [measured]"), NeckRom);
		Neck.Axis[1] = Axis("lateral bend L", "lateral bend R", -1.0, -45.0, 45.0,
			Hill(36.0, 8.0, "Vasavada 2001 [measured]"), Hill(36.0, 8.0, "Vasavada 2001 [measured]"), NeckRom);
		Neck.Axis[2] = Axis("rotation L", "rotation R", 1.0, -80.0, 80.0,
			Hill(15.0, 8.0, "Vasavada 2001 [measured]"), Hill(15.0, 8.0, "Vasavada 2001 [measured]"), NeckRom);

		// ---- Contact geometry ----
		FBodyContacts& C = Out.Contacts;
		C.SoleHeelX = -HeelBehind - Spec.BootHeelExtraM;
		C.SoleToeX = FootLen - HeelBehind + Spec.BootToeExtraM;
		C.SoleHalfWidth = 0.5 * Spec.BootSoleWidthM;
		C.SoleZ = -(HAnkle + Spec.BootSoleM);
		C.BallOfFootX = -HeelBehind + Spec.BallOfFootFrac * FootLen;
		C.ArchX = -HeelBehind + 0.50 * FootLen;                          // [typical, confirm]
		C.GripCentreInHand = { 0.020 * SL, 0.0, -1.00 * Len(RowHand) };   // bar across the base of the fingers [typical, confirm]
		C.GripAxisInHand = { 0, 1, 0 };
		C.IschialL = { -0.030 * SL, 0.060 * SL, -0.080 * SL };            // [typical, confirm]
		C.IschialR = { -0.030 * SL, -0.060 * SL, -0.080 * SL };
		C.ButtockRadiusM = 0.040;                                        // soft tissue under the tuberosity [typical, confirm]
		// Knee: a sphere whose medial surface is 65 mm from the joint centre: half the knee's
		// width (~50 mm) plus the brace shell (~15 mm; Asterisk hinge 13 mm). [typical, confirm]
		C.KneeMedialL = { 0.0, -0.020 * SL, -Len(RowThigh) };
		C.KneeMedialR = { 0.0, 0.020 * SL, -Len(RowThigh) };
		C.KneeRadiusM = 0.045;
		return Out;
	}

	double FStrength::Available(double Theta, double W) const
	{
		double Angle = 1.0;
		if (C2 != 0.0)
		{
			// Anderson's fit, floored at 10 % outside the angles it was measured over.
			Angle = std::fmax(0.1, std::cos(C2 * (Theta - C3)));
		}
		double Vel = 1.0;
		const double Flen = 1.4;   // eccentric ceiling (Thelen 2003)
		if (C4 > 0.0)
		{
			const double Num = 2.0 * C4 * C5 + W * (C5 - 3.0 * C4);
			const double Den = 2.0 * C4 * C5 + W * (2.0 * C5 - 4.0 * C4);
			if (W >= 0.0)
			{
				Vel = Den > 1.0e-9 ? std::clamp(Num / Den, 0.0, 1.0) : 0.0;
			}
			else
			{
				Vel = Den > 1.0e-9 ? std::fmin(Flen, (Num / Den) * (1.0 - C6 * W)) : Flen;
			}
		}
		else
		{
			const double V = W / OmegaMaxRadS;
			Vel = W >= 0.0 ? std::fmax(0.0, (1.0 - V) / (1.0 + V / 0.25)) : Flen - (Flen - 1.0) / (1.0 - W / (0.1 * OmegaMaxRadS));
		}
		return IsoNm * Angle * Vel;
	}

	double FStrength::VelocitySlopeAtZero() const
	{
		if (C4 > 0.0)
		{
			return (C4 - C5) / (2.0 * C4 * C5);
		}
		return -(1.0 + 1.0 / 0.25) / OmegaMaxRadS;
	}

	void JointCoordsFromMatrix(EJointParam P, const FMat3& R, double C[3])
	{
		if (P == EJointParam::EulerYXZ)
		{
			const FEulerYXZ E = EulerYXZFromMatrix(R);
			C[0] = E.Y;
			C[1] = E.X;
			C[2] = E.Z;
			return;
		}
		// Swing: the rotation vector (perpendicular to z) that takes z onto the child's z.
		const FVec3 Zc = R.Column(2);
		const double Angle = std::acos(std::clamp(Zc.Z, -1.0, 1.0));
		const double S = std::sqrt(Zc.X * Zc.X + Zc.Y * Zc.Y);
		const double Scale = S > 1.0e-12 ? Angle / S : 1.0;
		const FVec3 Swing{ -Zc.Y * Scale, Zc.X * Scale, 0.0 };
		const FQuatD Q = FQuatD::FromMatrix(R);
		const FQuatD Twist = FQuatD::FromRotationVector(Swing).Conjugate() * Q;
		C[0] = Swing.Y;
		C[1] = Swing.X;
		C[2] = std::remainder(2.0 * std::atan2(Twist.Z, Twist.W), 2.0 * DaBike::KPi);
	}

	FQuatD JointRotationFromCoords(EJointParam P, const double C[3])
	{
		if (P == EJointParam::EulerYXZ)
		{
			return FQuatD::AxisAngle({ 0, 1, 0 }, C[0]) * FQuatD::AxisAngle({ 1, 0, 0 }, C[1]) * FQuatD::AxisAngle({ 0, 0, 1 }, C[2]);
		}
		return FQuatD::FromRotationVector({ C[1], C[0], 0.0 }) * FQuatD::AxisAngle({ 0, 0, 1 }, C[2]);
	}

	FMat3 JointRateJacobianChild(EJointParam P, const double C[3])
	{
		if (P == EJointParam::EulerYXZ)
		{
			return EulerYXZRateJacobianChild(FEulerYXZ{ C[0], C[1], C[2] });
		}
		// Central differences on the rotation: exact to ~1e-10 in double precision.
		const double Eps = 1.0e-6;
		const FQuatD Q0 = JointRotationFromCoords(P, C).Conjugate();
		FVec3 Col[3];
		for (int K = 0; K < 3; ++K)
		{
			double Cp[3] = { C[0], C[1], C[2] };
			double Cm[3] = { C[0], C[1], C[2] };
			Cp[K] += Eps;
			Cm[K] -= Eps;
			const FVec3 Wp = (Q0 * JointRotationFromCoords(P, Cp)).ToRotationVector();
			const FVec3 Wm = (Q0 * JointRotationFromCoords(P, Cm)).ToRotationVector();
			Col[K] = (Wp - Wm) / (2.0 * Eps);
		}
		return FMat3::FromColumns(Col[0], Col[1], Col[2]);
	}

	void JointCoords(const FJointSpec& J, const FMat3& R, double C[3])
	{
		JointCoordsFromMatrix(J.Param, J.Neutral.Conjugate().ToMatrix() * R, C);
	}

	void AnatomicalFromMatrix(const FJointSpec& J, const FMat3& R, double Out[3])
	{
		double C[3];
		JointCoords(J, R, C);
		for (int K = 0; K < 3; ++K)
		{
			Out[K] = J.Axis[K].Sign * C[K];
		}
	}

	void AnatomicalAngles(const FRiderModel& Model, const FMultibodyState& State, ESeg S, double OutRad[3])
	{
		const FJointSpec& J = Model.Joints[Idx(S)];
		const int I = Idx(S);
		if (J.NumAxes == 1)
		{
			OutRad[0] = J.Axis[0].Sign * State.Coord[I];
			OutRad[1] = OutRad[2] = 0.0;
			return;
		}
		AnatomicalFromMatrix(J, State.Rot[I].ToMatrix(), OutRad);
	}

	FQuatD JointRotationFromAnatomical(const FRiderModel& Model, ESeg S, const double AnatRad[3])
	{
		const FJointSpec& J = Model.Joints[Idx(S)];
		const double C[3] = { AnatRad[0] / J.Axis[0].Sign, AnatRad[1] / J.Axis[1].Sign, AnatRad[2] / J.Axis[2].Sign };
		return J.Neutral * JointRotationFromCoords(J.Param, C);
	}
}
