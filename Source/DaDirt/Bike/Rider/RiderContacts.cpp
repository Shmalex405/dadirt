// RiderContacts.cpp — boot on peg, hand on grip, seat, knees. Engine-free.

#include "Bike/Rider/RiderContacts.h"

#include "Bike/Common/BikeCommon.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Rider
{
	FQuatD FBikeTouchSpec::SteeringToFrame() const
	{
		return FQuatD::AxisAngle({ 0, 1, 0 }, -RakeRad);
	}

	FVec3 FBikeTouchSpec::SteeringPointInFrame(const FVec3& P) const
	{
		return TopClampInFrame + SteeringToFrame().Rotate(P);
	}

	FVec3 FBikeTouchSpec::FramePointInSteering(const FVec3& P) const
	{
		return SteeringToFrame().Conjugate().Rotate(P - TopClampInFrame);
	}

	namespace ContactDetail
	{
		FVec3 Tangential(const FVec3& V, const FVec3& N) { return V - N * Dot(V, N); }

		FVec3 CapLength(const FVec3& V, double Max)
		{
			const double L = Length(V);
			return (L > Max && L > 0.0) ? V * (Max / L) : V;
		}

		/** Angle into [-pi, pi]; finite-time for any input (a blown-up state must not hang). */
		double WrapPi(double A)
		{
			return std::isfinite(A) ? std::remainder(A, 2.0 * DaBike::KPi) : 0.0;
		}

		/** Applies +F to the rider body and -F to the bike body, both at world point P. */
		void ApplyPair(const FMultibodyScratch& Kin, int RiderBody, int BikeBody, const FVec3& F, const FVec3& P,
			std::vector<FSVec>* Fext)
		{
			if (!Fext)
			{
				return;
			}
			AddWorldForceAtPoint(Kin.Kin[RiderBody], F, P, (*Fext)[RiderBody]);
			AddWorldForceAtPoint(Kin.Kin[BikeBody], -F, P, (*Fext)[BikeBody]);
		}

		void ApplyCouple(const FMultibodyScratch& Kin, int RiderBody, int BikeBody, const FVec3& M, std::vector<FSVec>* Fext)
		{
			if (!Fext)
			{
				return;
			}
			AddWorldTorque(Kin.Kin[RiderBody], M, (*Fext)[RiderBody]);
			AddWorldTorque(Kin.Kin[BikeBody], -M, (*Fext)[BikeBody]);
		}

		void Accumulate(FContactReport* Report, EContact C, const FVec3& F, const FVec3& P, double Weight)
		{
			if (!Report)
			{
				return;
			}
			const int I = static_cast<int>(C);
			const double Mag = Length(F);
			Report->ForceOnRider[I] += F * Weight;
			Report->Point[I] += P * (Weight * Mag);
			Report->Weight[I] += Weight * Mag;
		}

		/**
		 * A sphere on the rider (centre CLocal in RiderBody, radius R) against a
		 * plane of the bike (point and outward normal in the frame body's
		 * coordinates), inside a box test done by the caller. Friction anchor is a
		 * material point of the BIKE (frame-body coordinates).
		 */
		struct FSphereOnPlane
		{
			int RiderBody = 0, BikeBody = 0;
			FVec3 CLocal;
			double Radius = 0.0;
			FVec3 PlanePointBike, PlaneNormalBike;
			double K = 0.0, C = 0.0, Mu = 0.0;
		};

		/** Returns the force on the rider (zero when apart) and the contact point. */
		bool SpherePlane(const FSphereOnPlane& S, const FMultibodyScratch& Kin, FStickAnchor& Anchor, bool bSlide,
			FVec3& OutF, FVec3& OutP)
		{
			const FBodyKinematics& RK = Kin.Kin[S.RiderBody];
			const FBodyKinematics& BK = Kin.Kin[S.BikeBody];
			const FVec3 Cw = WorldPoint(RK, S.CLocal);
			const FVec3 N = BK.Rot * S.PlaneNormalBike;
			const FVec3 Pp = WorldPoint(BK, S.PlanePointBike);
			const double Height = Dot(Cw - Pp, N);
			const double Pen = S.Radius - Height;
			OutF = {};
			if (Pen <= 0.0)
			{
				if (bSlide)
				{
					Anchor.bActive = false;
				}
				return false;
			}
			const FVec3 P = Cw - N * Height;     // the sphere centre's foot on the plane
			OutP = P;
			const FVec3 PRiderLocal = RK.Rot.Transposed() * (P - RK.Pos);
			const FVec3 PBikeLocal = BK.Rot.Transposed() * (P - BK.Pos);
			const FVec3 VRel = WorldPointVelocity(RK, PRiderLocal) - WorldPointVelocity(BK, PBikeLocal);
			const double Fn = std::fmax(0.0, S.K * Pen - S.C * Dot(VRel, N));
			FVec3 Stick;
			if (Anchor.bActive)
			{
				Stick = Tangential(P - WorldPoint(BK, Anchor.Local), N);
			}
			FVec3 Ft = Stick * -S.K - Tangential(VRel, N) * S.C;
			const double FtMax = S.Mu * Fn;
			if (bSlide)
			{
				if (!Anchor.bActive)
				{
					Anchor.bActive = true;
					Anchor.Local = PBikeLocal;
				}
				else if (Length(Stick) * S.K > FtMax)
				{
					const double L = Length(Stick);
					const FVec3 NewAnchor = P - Stick * (FtMax / (S.K * L));
					Anchor.Local = BK.Rot.Transposed() * (NewAnchor - BK.Pos);
				}
			}
			Ft = CapLength(Ft, FtMax);
			OutF = N * Fn + Ft;
			return true;
		}
	}

	FVec3 FRiderContacts::PegPointFrame(int Side, int I) const
	{
		const double Y = Side == 0 ? 1.0 : -1.0;
		const int Fore = I % KPegFore;
		const int Out = I / KPegFore;
		const double X = Touch.PegTopCentreL.X + (static_cast<double>(Fore) / (KPegFore - 1) - 0.5) * Touch.PegForeAftM;
		const double YIn = std::fabs(Touch.PegTopCentreL.Y) - 0.5 * Touch.PegOutwardM;
		const double YAbs = YIn + (static_cast<double>(Out) + 0.5) / KPegOut * Touch.PegOutwardM;
		return { X, Y * YAbs, Touch.PegTopCentreL.Z };
	}

	void FRiderContacts::GripWorld(int Side, const FBikeLink& Link, const FMultibodyScratch& Kin, FVec3& Centre,
		FVec3& AxisOut, FVec3& Ref) const
	{
		const double Y = Side == 0 ? 1.0 : -1.0;
		const FBodyKinematics& SK = Kin.Kin[Link.SteeringBody];
		const FVec3 CS = Touch.FramePointInSteering({ Touch.GripCentreFrameL.X, Y * Touch.GripCentreFrameL.Y, Touch.GripCentreFrameL.Z });
		const FVec3 AS = Touch.SteeringToFrame().Conjugate().Rotate(
			Normalized(FVec3{ Touch.GripAxisOutL.X, Y * Touch.GripAxisOutL.Y, Touch.GripAxisOutL.Z }));
		const FVec3 CBody = Link.SteeringOriginInBody + Link.SteeringFrameInBody.Rotate(CS);
		Centre = WorldPoint(SK, CBody);
		AxisOut = SK.Rot * Link.SteeringFrameInBody.Rotate(AS);
		const FVec3 Up = SK.Rot * Link.SteeringFrameInBody.Rotate({ 0, 0, 1 });
		Ref = Normalized(Up - AxisOut * Dot(Up, AxisOut));
	}

	void FRiderContacts::Forces(const FRiderModel& Rider, int RiderFirst, const FBikeLink& Link, const FMultibodyScratch& Kin,
		const FContactDrive& Drive, double Weight, std::vector<FSVec>& Fext, FContactReport* Report) const
	{
		Evaluate(Rider, RiderFirst, Link, Kin, Drive, Weight, &Fext, Report, nullptr);
	}

	void FRiderContacts::EndSubstep(const FRiderModel& Rider, int RiderFirst, const FBikeLink& Link, const FMultibodyScratch& Kin,
		const FContactDrive& Drive)
	{
		FContactState Next = State;
		Evaluate(Rider, RiderFirst, Link, Kin, Drive, 0.0, nullptr, nullptr, &Next);
		State = Next;
	}

	void FRiderContacts::Evaluate(const FRiderModel& Rider, int RiderFirst, const FBikeLink& Link, const FMultibodyScratch& Kin,
		const FContactDrive& Drive, double Weight, std::vector<FSVec>* Fext, FContactReport* Report, FContactState* Slide) const
	{
		using namespace ContactDetail;
		const bool bSlide = Slide != nullptr;
		FContactState Scratch = State;                 // pure evaluation reads a copy it may touch
		FContactState& CS = bSlide ? *Slide : Scratch;
		const FBodyContacts& G = Rider.Contacts;
		const FBodyKinematics& FK = Kin.Kin[Link.FrameBody];

		for (int Side = 0; Side < 2; ++Side)
		{
			// ---------------- Boot sole on the peg ----------------
			{
				const int FootBody = RiderFirst + Idx(Side == 0 ? ESeg::FootL : ESeg::FootR);
				const FBodyKinematics& RK = Kin.Kin[FootBody];
				const FMat3 Rt = RK.Rot.Transposed();
				const FVec3 N = RK.Rot * FVec3{ 0, 0, 1 };   // pushes the foot up off the peg
				const double K = Spec.SoleStiffnessNPerM / KPegPoints;
				const double C = Spec.SoleDampingNsPerM / KPegPoints;
				FVec3 FSum;
				FVec3 PWeighted;
				double PW = 0.0;
				for (int I = 0; I < KPegPoints; ++I)
				{
					FStickAnchor& Anchor = CS.PegAnchor[Side][I];
					const FVec3 Pw = WorldPoint(FK, PegPointFrame(Side, I));
					const FVec3 Pl = Rt * (Pw - RK.Pos);
					const bool bUnderSole = Pl.X >= G.SoleHeelX && Pl.X <= G.SoleToeX && std::fabs(Pl.Y) <= G.SoleHalfWidth;
					const double Pen = Pl.Z - G.SoleZ;
					if (!bUnderSole || Pen <= 0.0)
					{
						if (bSlide)
						{
							Anchor.bActive = false;
						}
						continue;
					}
					// The rider's material point touching this peg point: on the sole, above it.
					const FVec3 RLocal{ Pl.X, Pl.Y, G.SoleZ };
					const FVec3 Rw = WorldPoint(RK, RLocal);
					const FVec3 PegLocal = FK.Rot.Transposed() * (Pw - FK.Pos);
					const FVec3 VRel = WorldPointVelocity(RK, RLocal) - WorldPointVelocity(FK, PegLocal);
					const double Fn = std::fmax(0.0, K * Pen - C * Dot(VRel, N));
					FVec3 Stick;
					if (Anchor.bActive)
					{
						Stick = Tangential(WorldPoint(RK, Anchor.Local) - Pw, N);
					}
					FVec3 Ft = Stick * -K - Tangential(VRel, N) * C;
					const double FtMax = Touch.PegFriction * Fn;
					if (bSlide)
					{
						if (!Anchor.bActive)
						{
							Anchor.bActive = true;
							Anchor.Local = RLocal;
						}
						else if (Length(Stick) * K > FtMax)
						{
							const double L = Length(Stick);
							const FVec3 NewW = Pw + Stick * (FtMax / (K * L));
							Anchor.Local = Rt * (NewW - RK.Pos);
							Anchor.Local.Z = G.SoleZ;
						}
					}
					Ft = CapLength(Ft, FtMax);
					const FVec3 F = N * Fn + Ft;
					// One point for both bodies: on the sole, over the peg point.
					ApplyPair(Kin, FootBody, Link.FrameBody, F, Rw, Fext);
					FSum += F;
					PWeighted += Rw * Length(F);
					PW += Length(F);
				}
				if (PW > 0.0)
				{
					Accumulate(Report, Side == 0 ? EContact::PegL : EContact::PegR, FSum, PWeighted / PW, Weight);
				}
			}

			// ---------------- Buttocks on the seat ----------------
			{
				FSphereOnPlane S;
				S.RiderBody = RiderFirst + Idx(ESeg::Pelvis);
				S.BikeBody = Link.FrameBody;
				S.CLocal = Side == 0 ? G.IschialL : G.IschialR;
				S.Radius = G.ButtockRadiusM;
				S.PlanePointBike = { 0, 0, Touch.SeatTopZ };
				S.PlaneNormalBike = { 0, 0, 1 };
				S.K = Spec.SeatStiffnessNPerM;
				S.C = Spec.SeatDampingNsPerM;
				S.Mu = Touch.SeatFriction;
				const FVec3 Cf = FK.Rot.Transposed() * (WorldPoint(Kin.Kin[S.RiderBody], S.CLocal) - FK.Pos);
				const bool bOver = Cf.X >= Touch.SeatRearX && Cf.X <= Touch.SeatFrontX && std::fabs(Cf.Y) <= Touch.SeatHalfWidth;
				FVec3 F, P;
				if (bOver && SpherePlane(S, Kin, CS.SeatAnchor[Side], bSlide, F, P))
				{
					ApplyPair(Kin, S.RiderBody, S.BikeBody, F, P, Fext);
					Accumulate(Report, Side == 0 ? EContact::SeatL : EContact::SeatR, F, P, Weight);
				}
				else if (bSlide)
				{
					CS.SeatAnchor[Side].bActive = false;
				}
			}

			// ---------------- Knee on the shroud ----------------
			{
				const double Y = Side == 0 ? 1.0 : -1.0;
				FSphereOnPlane S;
				S.RiderBody = RiderFirst + Idx(Side == 0 ? ESeg::ThighL : ESeg::ThighR);
				S.BikeBody = Link.FrameBody;
				S.CLocal = Side == 0 ? G.KneeMedialL : G.KneeMedialR;
				S.Radius = G.KneeRadiusM;
				S.PlanePointBike = { 0, Y * Touch.ShroudHalfWidth, 0 };
				S.PlaneNormalBike = { 0, Y, 0 };
				S.K = Spec.KneeStiffnessNPerM;
				S.C = Spec.KneeDampingNsPerM;
				S.Mu = Touch.ShroudFriction;
				const FVec3 Cf = FK.Rot.Transposed() * (WorldPoint(Kin.Kin[S.RiderBody], S.CLocal) - FK.Pos);
				const bool bBeside = Cf.X >= Touch.ShroudX0 && Cf.X <= Touch.ShroudX1 && Cf.Z >= Touch.ShroudZ0 && Cf.Z <= Touch.ShroudZ1;
				FVec3 F, P;
				if (bBeside && SpherePlane(S, Kin, CS.KneeAnchor[Side], bSlide, F, P))
				{
					ApplyPair(Kin, S.RiderBody, S.BikeBody, F, P, Fext);
					Accumulate(Report, Side == 0 ? EContact::KneeL : EContact::KneeR, F, P, Weight);
				}
				else if (bSlide)
				{
					CS.KneeAnchor[Side].bActive = false;
				}
			}

			// ---------------- Hand on the grip ----------------
			if (CS.bHolding[Side])
			{
				const int HandBody = RiderFirst + Idx(Side == 0 ? ESeg::HandL : ESeg::HandR);
				const FBodyKinematics& HK = Kin.Kin[HandBody];
				const FBodyKinematics& SK = Kin.Kin[Link.SteeringBody];
				FVec3 C, A, Ref;
				GripWorld(Side, Link, Kin, C, A, Ref);
				const FVec3 Hw = WorldPoint(HK, G.GripCentreInHand);
				const double T = Dot(Hw - C, A);
				const double Tc = std::clamp(T, -Touch.GripHalfLengthM, Touch.GripHalfLengthM);
				const FVec3 Q = C + A * Tc;                                   // point on the bar axis, both bodies
				const FVec3 QHandLocal = HK.Rot.Transposed() * (Q - HK.Pos);
				const FVec3 QBarLocal = SK.Rot.Transposed() * (Q - SK.Pos);
				const FVec3 VRel = WorldPointVelocity(HK, QHandLocal) - WorldPointVelocity(SK, QBarLocal);
				const double GripN = std::fmax(0.0, Drive.GripForceN[Side]);

				if (bSlide && !CS.bGripRefSet[Side])
				{
					CS.GripAxialAnchor[Side] = T;
				}
				// Radial: the hand point pulled onto the bar axis.
				const FVec3 Disp = Q - Hw;
				const FVec3 DispR = Disp - A * Dot(Disp, A);
				FVec3 FR = DispR * Spec.GripRadialNPerM - (VRel - A * Dot(VRel, A)) * Spec.GripRadialNsPerM;
				// The palm pressing on the bar can push without limit; every other direction
				// is held by the fingers and limited by how hard they squeeze.
				const FVec3 Palm = HK.Rot * FVec3{ 1, 0, 0 };
				const double Push = Dot(FR, -Palm);
				const FVec3 PushPart = Push > 0.0 ? -Palm * Push : FVec3{};
				const FVec3 HeldPart = FR - PushPart;
				const double Hold = Spec.GripHoldPerGripForce * GripN;
				if (Report && Length(HeldPart) > Hold)
				{
					Report->bGripSaturated[Side] = true;
				}
				FR = PushPart + CapLength(HeldPart, Hold);
				// Axial: stuck where it grabbed, slides when friction is beaten; stops at the grip ends.
				double FA = (CS.GripAxialAnchor[Side] - T) * Spec.GripAxialNPerM - Dot(VRel, A) * Spec.GripAxialNsPerM;
				const double FAMax = Touch.GripFriction * 2.0 * GripN;   // fingers and palm both press [derived approx]
				if (bSlide && std::fabs(FA) > FAMax)
				{
					const double Excess = (std::fabs(FA) - FAMax) / Spec.GripAxialNPerM;
					CS.GripAxialAnchor[Side] += (FA > 0.0 ? -Excess : Excess);
				}
				FA = std::clamp(FA, -FAMax, FAMax);
				if (T > Touch.GripHalfLengthM)
				{
					FA -= (T - Touch.GripHalfLengthM) * 10.0 * Spec.GripAxialNPerM;
				}
				else if (T < -Touch.GripHalfLengthM)
				{
					FA += (-Touch.GripHalfLengthM - T) * 10.0 * Spec.GripAxialNPerM;
				}
				const FVec3 F = FR + A * FA;
				ApplyPair(Kin, HandBody, Link.SteeringBody, F, Q, Fext);
				Accumulate(Report, Side == 0 ? EContact::GripL : EContact::GripR, F, Q, Weight);

				// Tilt: the hand's grip axis held along the bar by a squeezed hand.
				const FVec3 WRel = HK.Rot * HK.Vel.A - SK.Rot * SK.Vel.A;
				const FVec3 HandAxis = HK.Rot * G.GripAxisInHand;
				const FVec3 Want = Side == 0 ? -A : A;
				FVec3 MT = Cross(HandAxis, Want) * Spec.GripTiltNmPerRad - (WRel - A * Dot(WRel, A)) * Spec.GripTiltNmsPerRad;
				MT = CapLength(MT, GripN * Spec.GripMomentArmM + 1.0e-3);
				// Roll about the bar: palm direction measured from the bar's reference.
				const FVec3 PalmPerp = Palm - A * Dot(Palm, A);
				const double Roll = std::atan2(Dot(Cross(Ref, PalmPerp), A), Dot(Ref, PalmPerp));
				const double RollRate = Dot(WRel, A);
				if (bSlide && !CS.bGripRefSet[Side])
				{
					CS.GripRollAnchor[Side] = Roll;
					CS.ThrottleClosedRoll = Side == 1 ? Roll : CS.ThrottleClosedRoll;
					CS.bGripRefSet[Side] = true;
				}
				double MRoll = 0.0;
				const double RollMax = Touch.GripFriction * 2.0 * GripN * Touch.GripRadiusM;
				if (Side == 0)
				{
					MRoll = -WrapPi(Roll - CS.GripRollAnchor[0]) * Spec.GripRollNmPerRad - RollRate * Spec.GripRollNmsPerRad;
					if (bSlide && std::fabs(MRoll) > RollMax)
					{
						const double Excess = (std::fabs(MRoll) - RollMax) / Spec.GripRollNmPerRad;
						CS.GripRollAnchor[0] += WrapPi(Roll - CS.GripRollAnchor[0]) > 0.0 ? Excess : -Excess;
					}
					MRoll = std::clamp(MRoll, -RollMax, RollMax);
				}
				else
				{
					// The throttle sleeve turns with the hand between its stops; the hand
					// feels the return spring and, at a stop, the stop up to grip friction.
					const double Twist = WrapPi(Roll - CS.ThrottleClosedRoll);
					const double Ret = Drive.ThrottleReturnTorqueNm >= 0.0 ? Drive.ThrottleReturnTorqueNm : Spec.ThrottleReturnTorqueNm;
					double Stop = 0.0;
					if (Twist < 0.0)
					{
						Stop = -Twist * Spec.ThrottleStopNmPerRad;
					}
					else if (Twist > Touch.ThrottleMaxTwistRad)
					{
						Stop = -(Twist - Touch.ThrottleMaxTwistRad) * Spec.ThrottleStopNmPerRad;
					}
					if (bSlide && std::fabs(Stop) > RollMax)
					{
						const double Excess = (std::fabs(Stop) - RollMax) / Spec.ThrottleStopNmPerRad;
						CS.ThrottleClosedRoll += Twist < 0.0 ? -Excess : Excess;
					}
					Stop = std::clamp(Stop, -RollMax, RollMax);
					MRoll = Stop - (Twist > 0.0 ? Ret : 0.0) - RollRate * Spec.GripRollNmsPerRad;
					if (Report)
					{
						Report->ThrottleTwistRad += Weight * std::clamp(Twist, 0.0, Touch.ThrottleMaxTwistRad);
					}
				}
				ApplyCouple(Kin, HandBody, Link.SteeringBody, MT + A * MRoll, Fext);
			}
		}
	}
}
