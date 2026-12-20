// RiderControl.cpp — pad mapping, posture plan, inverse kinematics and
// feed-forward. Engine-free.

#include "Bike/Rider/RiderControl.h"

#include "Bike/Common/BikeCommon.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Rider
{
	namespace ControlDetail
	{
		double Deg(double D) { return D * DaBike::KDegToRad; }
		double Lerp(double A, double B, double T) { return A + (B - A) * T; }

		double DeadZone(double V, double Dz)
		{
			const double A = std::fabs(V);
			if (A <= Dz)
			{
				return 0.0;
			}
			return std::copysign(std::min(1.0, (A - Dz) / (1.0 - Dz)), V);
		}

		/** Anatomical angles of a ball joint from its rotation matrix (child -> parent). */
		void AnatFromMatrix(const FJointSpec& J, const FMat3& R, double Out[3])
		{
			AnatomicalFromMatrix(J, R, Out);
		}

		/** Two-bone inverse kinematics: middle joint position for a chain Root -> End. */
		FVec3 TwoBone(const FVec3& Root, const FVec3& End, double L1, double L2, const FVec3& Pole, FVec3& OutEnd)
		{
			FVec3 D = End - Root;
			double Dist = Length(D);
			const FVec3 U = Dist > 1.0e-9 ? D / Dist : FVec3{ 0, 0, -1 };
			Dist = std::clamp(Dist, std::fabs(L1 - L2) + 1.0e-4, L1 + L2 - 1.0e-4);
			OutEnd = Root + U * Dist;
			const double CosA = std::clamp((L1 * L1 + Dist * Dist - L2 * L2) / (2.0 * L1 * Dist), -1.0, 1.0);
			const double SinA = std::sqrt(std::max(0.0, 1.0 - CosA * CosA));
			FVec3 V = Pole - U * Dot(Pole, U);
			V = Length(V) > 1.0e-9 ? Normalized(V) : Normalized(Cross(U, FVec3{ 0, 1, 0 }));
			return Root + (U * CosA + V * SinA) * L1;
		}

		/** Two-bone leg IK with the knee's sideways position fixed at KneeY: the knee
		 *  circle point with that y, the more forward of the two (or the closest y). */
		FVec3 KneeOnPlane(const FVec3& Hip, const FVec3& Ankle, double L1, double L2, double KneeY, FVec3& OutAnkle)
		{
			FVec3 D = Ankle - Hip;
			double Dist = Length(D);
			const FVec3 U = Dist > 1.0e-9 ? D / Dist : FVec3{ 0, 0, -1 };
			Dist = std::clamp(Dist, std::fabs(L1 - L2) + 1.0e-4, L1 + L2 - 1.0e-4);
			OutAnkle = Hip + U * Dist;
			const double CosA = std::clamp((L1 * L1 + Dist * Dist - L2 * L2) / (2.0 * L1 * Dist), -1.0, 1.0);
			const double SinA = std::sqrt(std::max(0.0, 1.0 - CosA * CosA));
			const FVec3 E1 = Normalized(FVec3{ 1, 0, 0 } - U * U.X);
			const FVec3 E2 = Cross(U, E1);
			// Knee y = Hip.y + L1 (U.y CosA + SinA (E1.y cos p + E2.y sin p)) = KneeY
			const double A = L1 * SinA * E1.Y;
			const double Bc = L1 * SinA * E2.Y;
			const double C = KneeY - Hip.Y - L1 * U.Y * CosA;
			const double R = std::sqrt(A * A + Bc * Bc);
			double Best = 0.0;
			if (R > 1.0e-9)
			{
				const double Base = std::atan2(Bc, A);
				const double Spread = std::acos(std::clamp(C / R, -1.0, 1.0));
				const double P1 = Base + Spread, P2 = Base - Spread;
				const auto KneeX = [&](double Ph) { return U.X * CosA + SinA * (E1.X * std::cos(Ph) + E2.X * std::sin(Ph)); };
				Best = KneeX(P1) >= KneeX(P2) ? P1 : P2;
			}
			return Hip + (U * CosA + (E1 * std::cos(Best) + E2 * std::sin(Best)) * SinA) * L1;
		}

		double AngleBetween(const FVec3& A, const FVec3& B)
		{
			return std::acos(std::clamp(Dot(Normalized(A), Normalized(B)), -1.0, 1.0));
		}
	}

	FRiderIntent MapPad(const FPadState& Pad, const FPadMapping& Map, FPadLatch& Latch)
	{
		using namespace ControlDetail;
		FRiderIntent I;
		const uint32_t Now = Pad.Buttons;
		const uint32_t Pressed = Now & ~Latch.Previous;
		Latch.Previous = Now;
		if (Pressed & Map.StandToggle)
		{
			Latch.bStand = !Latch.bStand;
		}
		I.Steer = -DeadZone(Pad.LeftX, Map.StickDeadzone);          // stick left = bars left
		I.BarPush = DeadZone(Pad.LeftY, Map.StickDeadzone);
		I.HipForeAft = DeadZone(Pad.RightY, Map.StickDeadzone);
		I.Lean = -DeadZone(Pad.RightX, Map.StickDeadzone);          // stick left = body left (+y)
		I.Throttle = std::clamp(Pad.RightTrigger, 0.0, 1.0);
		I.FrontBrake = std::clamp(Pad.LeftTrigger, 0.0, 1.0);
		I.RearBrake = (Now & Map.RearBrake) ? 1.0 : 0.0;
		I.Clutch = (Now & Map.Clutch) ? 1.0 : 0.0;
		I.bStand = Latch.bStand;
		I.bBrace = (Now & Map.Brace) != 0;
		I.bLegOut = (Now & Map.LegOut) != 0;
		I.Shift = (Pressed & Map.ShiftUp) ? 1 : ((Pressed & Map.ShiftDown) ? -1 : 0);
		return I;
	}

	void FRiderBrain::Step(const FPadState& Pad, const FBrainInput& In, FRiderPlan& Out)
	{
		using namespace ControlDetail;
		const FRiderIntent Intent = MapPad(Pad, Mapping, Latch);
		const double Dt = In.Dt;
		const auto Follow = [Dt](double& V, double Want, double TimeS)
		{
			V += (Want - V) * (1.0 - std::exp(-Dt / TimeS));
		};
		if (!Smooth.bInit)
		{
			Smooth.Stand = Intent.bStand ? 1.0 : 0.0;
			Smooth.bInit = true;
		}
		// Standing up and sitting down move at a human pace, not instantly.
		const double StandWant = Intent.bStand ? 1.0 : 0.0;
		const double StandStep = Dt / Style.StandTimeS;
		Smooth.Stand += std::clamp(StandWant - Smooth.Stand, -StandStep, StandStep);
		Follow(Smooth.HipForeAft, Intent.HipForeAft, Style.MoveTimeS);
		Follow(Smooth.Lean, Intent.Lean, Style.MoveTimeS);
		Follow(Smooth.BarPush, Intent.BarPush, Style.MoveTimeS);
		Follow(Smooth.Steer, Intent.Steer, Style.MoveTimeS);
		Follow(Smooth.FrontBrake, Intent.FrontBrake, Style.PedalRiseS);
		Follow(Smooth.RearBrake, Intent.RearBrake, Style.PedalRiseS);
		Follow(Smooth.Clutch, Intent.Clutch, Style.PedalRiseS);

		// ---- Senses: felt gravity at the pegs, delayed like a long-latency response ----
		const FBodyKinematics& FK = In.Kin->Kin[In.Link->FrameBody];
		const FVec3 PegCentre = In.Contacts->Touch.PegTopCentreL;
		const FVec3 PegVel = WorldPointVelocity(FK, { PegCentre.X, 0.0, PegCentre.Z });
		FVec3 Accel;
		if (bHaveLastVel)
		{
			Accel = (PegVel - LastPegVel) / Dt;
		}
		LastPegVel = PegVel;
		bHaveLastVel = true;
		const FVec3 GFelt = FK.Rot.Transposed() * (In.Gravity - Accel);
		const int Delay = std::max(1, static_cast<int>(std::lround(Style.SenseDelayS / Dt)));
		if (static_cast<int>(GHistory.size()) != Delay)
		{
			GHistory.assign(Delay, FK.Rot.Transposed() * In.Gravity);
			HistoryHead = 0;
		}
		// The rider's own drift over the bike, felt through the feet, hands and inner ear.
		const FMomentum Mo = ComputeMomentum(*In.MB, *In.Kin, In.Gravity, In.RiderFirst, In.RiderFirst + KNumSeg);
		const FVec3 ComLocal = FK.Rot.Transposed() * (Mo.Com - FK.Pos);
		const FVec3 VelRel = FK.Rot.Transposed() * (Mo.Linear / Mo.Mass - WorldPointVelocity(FK, ComLocal));
		if (static_cast<int>(VelHistory.size()) != Delay)
		{
			VelHistory.assign(Delay, FVec3{});
		}
		const FVec3 GSensed = GHistory[HistoryHead];
		ComVelSensed = VelHistory[HistoryHead];
		GHistory[HistoryHead] = GFelt;
		VelHistory[HistoryHead] = VelRel;
		HistoryHead = (HistoryHead + 1) % Delay;

		// Balance: under acceleration the support force must still pass through the
		// CoM, so the rider moves it forward by h a / g (backward when braking).
		const double H = 0.9;   // CoM height above the pegs, standing [derived from the posture; refined below]
		const double Tilt = GSensed.Z < -1.0 ? (-GSensed.X / -GSensed.Z) : 0.0;
		const double BalanceWant = std::clamp(H * Tilt * Smooth.Stand, -Style.BalanceRangeM, Style.BalanceRangeM);
		Follow(BalanceX, BalanceWant, Style.BalanceTimeS);

		Plan(Intent, Smooth, In, GSensed, Out, false);

		// Controls: the trigger sets the finger or boot force; the throttle is the hand's real twist.
		Out.Controls.FrontBrakeLeverForceN = Smooth.FrontBrake * Style.FrontLeverMaxN;
		Out.Controls.RearBrakePedalForceN = Smooth.RearBrake * Style.RearPedalMaxN;
		Out.Controls.ClutchLeverForceN = Smooth.Clutch * Style.ClutchLeverMaxN;
		Out.Controls.ThrottleTwistRad = In.ThrottleTwistRad;
		Out.Controls.ShiftEvent = Intent.Shift;
		Out.Controls.ShiftBootForceN = Intent.Shift != 0 ? Style.ShiftBootForceN : 0.0;
	}

	void FRiderBrain::PlanStatic(const FRiderIntent& Intent, const FBrainInput& In, FRiderPlan& Out)
	{
		FSmoothed S;
		S.Stand = Intent.bStand ? 1.0 : 0.0;
		S.HipForeAft = Intent.HipForeAft;
		S.Lean = Intent.Lean;
		S.BarPush = Intent.BarPush;
		S.Steer = Intent.Steer;
		S.bInit = true;
		Smooth = S;
		Latch.bStand = Intent.bStand;
		const FBodyKinematics& FK = In.Kin->Kin[In.Link->FrameBody];
		BalanceX = 0.0;
		ComVelSensed = {};
		Plan(Intent, S, In, FK.Rot.Transposed() * In.Gravity, Out, true);
	}

	void FRiderBrain::Plan(const FRiderIntent& Intent, const FSmoothed& S, const FBrainInput& In, const FVec3& GF, FRiderPlan& Out,
		bool bStatic)
	{
		using namespace ControlDetail;
		const FRiderModel& M = *In.Model;
		const FBodyContacts& G = M.Contacts;
		const FBikeTouchSpec& Touch = In.Contacts->Touch;
		const FBodyKinematics& FK = In.Kin->Kin[In.Link->FrameBody];
		const FMat3 FRt = FK.Rot.Transposed();
		const std::vector<FBodyDef>& Bodies = M.Body.Bodies;
		const double St = S.Stand;
		const double Lt = M.SegLengthM[Idx(ESeg::ThighL)];
		const double Ls = M.SegLengthM[Idx(ESeg::ShankL)];
		const double Lu = M.SegLengthM[Idx(ESeg::UpperArmL)];
		const double Lf = M.SegLengthM[Idx(ESeg::ForearmL)];
		const double HipHalf = Bodies[Idx(ESeg::ThighL)].JointPosInParent.Y;
		FJointCommand& Cmd = Out.Joints;
		Out.Stand = St;

		// ---- Feet: flat on the pegs, balls of the feet standing, arches seated ----
		const double FootContactX = Lerp(G.ArchX, G.BallOfFootX, St);
		FVec3 Ankle[2];
		FVec3 PegC[2];
		for (int Side = 0; Side < 2; ++Side)
		{
			const double Y = Side == 0 ? 1.0 : -1.0;
			PegC[Side] = { Touch.PegTopCentreL.X, Y * Touch.PegTopCentreL.Y, Touch.PegTopCentreL.Z };
			Ankle[Side] = PegC[Side] - FVec3{ FootContactX, 0.0, G.SoleZ };
		}

		// ---- Pelvis ----
		const double PelvisPitch = Deg(Lerp(Style.SeatPelvisPitchDeg, Style.StandPelvisPitchDeg, St));
		const double LeanRad = S.Lean * Deg(Style.LeanMaxDeg);
		const FQuatD PelvisRot = FQuatD::AxisAngle({ 1, 0, 0 }, -0.3 * LeanRad) * FQuatD::AxisAngle({ 0, 1, 0 }, PelvisPitch);
		// Standing: the hips sit where the legs put them at the style's knee bend.
		const double Knee = Deg(Style.StandKneeDeg);
		const double Reach = std::sqrt(Lt * Lt + Ls * Ls + 2.0 * Lt * Ls * std::cos(Knee));
		// Pushing the bars away sends the body back as the arms extend (and pulling brings it
		// over the bars): the whole rider moves against the bike, not just the hands.
		const double StandX = Touch.PegTopCentreL.X - Style.StandHipBehindPegM + S.HipForeAft * Style.StandTravelM + BalanceX
			- Style.SwayDampS * ComVelSensed.X - S.BarPush * Style.ArmReachM;
		const double Dx = StandX - Ankle[0].X;
		const double Dy = std::fabs(Ankle[0].Y) - HipHalf;
		const double StandZ = Ankle[0].Z + std::sqrt(std::max(0.01, Reach * Reach - Dx * Dx - Dy * Dy));
		// Seated: the ischial spheres resting on the seat, a little sunk in.
		const FVec3 IschialRot = PelvisRot.Rotate(G.IschialL);
		const double SeatX = Style.SeatHipX + S.HipForeAft * Style.SeatTravelM;
		const double SeatZ = Touch.SeatTopZ + G.ButtockRadiusM - Style.SeatSinkM - IschialRot.Z;
		const FVec3 PelvisPos{ Lerp(SeatX, StandX, St), S.Lean * Style.LeanHipShiftM, Lerp(SeatZ, StandZ, St) };
		Out.PelvisTargetFrame = PelvisPos;

		// ---- Trunk and head ----
		const double ThoraxPitch = Deg(Lerp(Style.SeatThoraxPitchDeg, Style.StandThoraxPitchDeg, St)) - S.BarPush * Deg(Style.BarPushTrunkDeg);
		const double SpineFlex = 0.5 * (ThoraxPitch - PelvisPitch);
		const double SpineBend = 0.5 * 0.7 * LeanRad;
		const double Neck = Deg(Style.HeadPitchDeg) - ThoraxPitch;
		Cmd.Target[Idx(ESeg::Abdomen)] = { SpineFlex, SpineBend, 0.0 };
		Cmd.Target[Idx(ESeg::Thorax)] = { SpineFlex, SpineBend, 0.0 };
		Cmd.Target[Idx(ESeg::Head)] = { Neck, -0.7 * LeanRad, 0.0 };   // head stays level with the horizon

		// Segment poses of the plan, frame coords (filled as the chain is solved).
		FQuatD R[KNumSeg];
		FVec3 P[KNumSeg];
		R[0] = PelvisRot;
		P[0] = PelvisPos;
		const auto Chain = [&](ESeg Seg, const FQuatD& Joint)
		{
			const int I = Idx(Seg);
			const int Par = Bodies[I].Parent;
			P[I] = P[Par] + R[Par].Rotate(Bodies[I].JointPosInParent);
			R[I] = R[Par] * Joint;
		};
		for (ESeg Seg : { ESeg::Abdomen, ESeg::Thorax, ESeg::Head })
		{
			const double* A = Cmd.Target[Idx(Seg)].data();
			Chain(Seg, JointRotationFromAnatomical(M, Seg, A));
		}

		// ---- Legs ----
		for (int Side = 0; Side < 2; ++Side)
		{
			const double Y = Side == 0 ? 1.0 : -1.0;
			const ESeg Th = Side == 0 ? ESeg::ThighL : ESeg::ThighR;
			const ESeg Sh = Side == 0 ? ESeg::ShankL : ESeg::ShankR;
			const ESeg Ft = Side == 0 ? ESeg::FootL : ESeg::FootR;
			const FVec3 Hip = P[0] + R[0].Rotate(Bodies[Idx(Th)].JointPosInParent);
			// The knee goes round the bike, not through it: on the circle of possible knee
			// positions, take the one whose medial surface just meets the bodywork (a light
			// grip of KneeGripM), the forward one of the two.
			const FVec3 Medial = Side == 0 ? G.KneeMedialL : G.KneeMedialR;
			const double KneeY = Y * (Touch.ShroudHalfWidth + std::fabs(Medial.Y) + G.KneeRadiusM - Style.KneeGripM);
			const FJointAxis& AnkleFlex = M.Joints[Idx(Ft)].Axis[0];
			// The boot sits flat on the peg unless the ankle (and the boot's hinge stop) cannot
			// bend that far; then it tips on the peg's edge, toes down (or heel down), and the
			// contact moves to that edge. A few passes settle the shank angle. [derived]
			double FootPitch = 0.0;
			FQuatD FootTurn = FQuatD::Identity();   // roll and yaw on the peg, about the foot's own axes
			FMat3 RThigh, RShank, RFoot;
			double KneeFlex = 0.0;
			for (int Pass = 0; Pass < 6; ++Pass)
			{
				RFoot = (FQuatD::AxisAngle({ 0, 1, 0 }, FootPitch) * FootTurn).ToMatrix();   // + pitch = toes down
				const double EdgeX = FootPitch > 1.0e-6 ? 0.5 * Touch.PegForeAftM : (FootPitch < -1.0e-6 ? -0.5 * Touch.PegForeAftM : 0.0);
				const FVec3 PegPoint = PegC[Side] + FVec3{ EdgeX, 0.0, 0.0 };
				const FVec3 AnkleTarget = PegPoint - RFoot * FVec3{ FootContactX, 0.0, G.SoleZ };
				FVec3 AnkleReached;
				const FVec3 KneeP = KneeOnPlane(Hip, AnkleTarget, Lt, Ls, KneeY, AnkleReached);
				const FVec3 Zt = Normalized(Hip - KneeP);
				FVec3 Hinge = Cross(KneeP - Hip, AnkleReached - KneeP);
				if (Length(Hinge) < 1.0e-6)
				{
					Hinge = Cross(FVec3{ 1, 0, 0 }, Normalized(AnkleReached - Hip));
				}
				const FVec3 Yt = Normalized(Hinge);
				const FVec3 Xt = Cross(Yt, Zt);
				RThigh = FMat3::FromColumns(Xt, Yt, Zt);
				KneeFlex = AngleBetween(KneeP - Hip, AnkleReached - KneeP);
				RShank = RThigh * FQuatD::AxisAngle({ 0, 1, 0 }, KneeFlex).ToMatrix();
				double A[3];
				AnatFromMatrix(M.Joints[Idx(Ft)], RShank.Transposed() * RFoot, A);
				const double Margin = Deg(1.0);
				bool bInside = true;
				for (int K = 0; K < 3; ++K)
				{
					const FJointAxis& Ax = M.Joints[Idx(Ft)].Axis[K];
					double Excess = 0.0;
					if (A[K] > Ax.RomHiRad - Margin) Excess = A[K] - (Ax.RomHiRad - Margin);
					else if (A[K] < Ax.RomLoRad + Margin) Excess = A[K] - (Ax.RomLoRad + Margin);
					if (Excess == 0.0)
					{
						continue;
					}
					bInside = false;
					// Turning the boot about its own axis K by d changes anatomical angle K by Sign x d.
					const double Turn = -Ax.Sign * Excess;
					if (K == 0)
					{
						FootPitch += Turn;
					}
					else
					{
						FootTurn = FootTurn * FQuatD::AxisAngle(K == 1 ? FVec3{ 1, 0, 0 } : FVec3{ 0, 0, 1 }, Turn);
					}
				}
				if (bInside)
				{
					break;
				}
			}
			(void)AnkleFlex;
			double A[3];
			AnatFromMatrix(M.Joints[Idx(Th)], R[0].ToMatrix().Transposed() * RThigh, A);
			Cmd.Target[Idx(Th)] = { A[0], A[1], A[2] };
			Cmd.Target[Idx(Sh)] = { KneeFlex, 0.0, 0.0 };
			AnatFromMatrix(M.Joints[Idx(Ft)], RShank.Transposed() * RFoot, A);
			Cmd.Target[Idx(Ft)] = { A[0], A[1], A[2] };
		}

		// ---- Arms: hands on the grips, elbows up ----
		const double ElbowUp = Lerp(Style.ElbowUpSeated, Style.ElbowUpStanding, St);
		for (int Side = 0; Side < 2; ++Side)
		{
			const double Y = Side == 0 ? 1.0 : -1.0;
			const ESeg Ua = Side == 0 ? ESeg::UpperArmL : ESeg::UpperArmR;
			const ESeg Fa = Side == 0 ? ESeg::ForearmL : ESeg::ForearmR;
			const ESeg Ha = Side == 0 ? ESeg::HandL : ESeg::HandR;
			// The chest the arms hang from is the PLANNED one: the arms help hold the body
			// where the plan puts it. (Aimed from the real chest, the arms only follow, and a
			// standing rider tips over the bars: tried, bench riderstatic.)
			(void)bStatic;
			const FQuatD ThoraxRot = R[Idx(ESeg::Thorax)];
			const FVec3 ThoraxPos = P[Idx(ESeg::Thorax)];
			const FVec3 Shoulder = ThoraxPos + ThoraxRot.Rotate(Bodies[Idx(Ua)].JointPosInParent);
			FVec3 Cw, Aw, Refw;
			In.Contacts->GripWorld(Side, *In.Link, *In.Kin, Cw, Aw, Refw);
			const FVec3 Axis = FRt * Aw;
			FVec3 Grip = FRt * (Cw - FK.Pos);
			{
				const double SteerSign = Side == 0 ? -1.0 : 1.0;   // bars left: left grip back, right forward
				Grip += Normalized(Grip - Shoulder) * (S.BarPush * Style.ArmReachM)
					+ FVec3{ SteerSign * S.Steer * Style.SteerReachM, 0.0, 0.0 };
			}
			// Hand orientation: grip axis along the bar, long axis toward the shoulder.
			const FVec3 Yh = Side == 0 ? -Axis : Axis;
			const FVec3 Wv = Shoulder - Grip;
			const FVec3 Zh = Normalized(Wv - Yh * Dot(Wv, Yh));
			const FVec3 Xh = Cross(Yh, Zh);
			FMat3 RHand = FMat3::FromColumns(Xh, Yh, Zh);
			if (Side == 1)
			{
				// The right wrist rolls the throttle open: about the outward bar axis.
				RHand = FQuatD::AxisAngle(Axis, Intent.Throttle * Touch.ThrottleMaxTwistRad).ToMatrix() * RHand;
			}
			const FVec3 Wrist = Grip - RHand * G.GripCentreInHand;
			// The elbow can sit anywhere on a circle round the shoulder-wrist line. People pick
			// the place that keeps shoulder and wrist comfortably inside their ranges; riders
			// also carry the elbows up. Search the circle for the least discomfort: joint
			// angles measured from the middle of each range, to the 4th power (soft inside,
			// steep near a limit), plus a reward for elbow height. [Rider.md 5.3]
			const FJointSpec& JS = M.Joints[Idx(Ua)];
			const FJointSpec& JW = M.Joints[Idx(Ha)];
			const FMat3 ThoraxT = ThoraxRot.ToMatrix().Transposed();
			FVec3 WristReached;
			FVec3 D = Wrist - Shoulder;
			double Dist = Length(D);
			const FVec3 U = Dist > 1.0e-9 ? D / Dist : FVec3{ 0, 0, -1 };
			Dist = std::clamp(Dist, std::fabs(Lu - Lf) + 1.0e-4, Lu + Lf - 1.0e-4);
			WristReached = Shoulder + U * Dist;
			const double CosA = std::clamp((Lu * Lu + Dist * Dist - Lf * Lf) / (2.0 * Lu * Dist), -1.0, 1.0);
			const double SinA = std::sqrt(std::max(0.0, 1.0 - CosA * CosA));
			const FVec3 E1 = Normalized(FVec3{ 0, 0, 1 } - U * U.Z);
			const FVec3 E2 = Cross(U, E1);
			// Flexion = 180 deg minus the interior angle at the elbow (law of cosines).
			const double ElbowFlex = DaBike::KPi - std::acos(std::clamp((Lu * Lu + Lf * Lf - Dist * Dist) / (2.0 * Lu * Lf), -1.0, 1.0));
			const auto Solve = [&](double Phi, FMat3& RUpper, FMat3& RFore, double AS[3], double AW[3])
			{
				const FVec3 Elbow = Shoulder + (U * CosA + (E1 * std::cos(Phi) + E2 * std::sin(Phi)) * SinA) * Lu;
				const FVec3 Zu = Normalized(Shoulder - Elbow);
				FVec3 Hinge = Cross(Elbow - Shoulder, WristReached - Elbow);
				if (Length(Hinge) < 1.0e-9)
				{
					Hinge = Cross(E1 * std::cos(Phi) + E2 * std::sin(Phi), U);
				}
				const FVec3 Yu = -Normalized(Hinge);
				RUpper = FMat3::FromColumns(Cross(Yu, Zu), Yu, Zu);
				RFore = RUpper * FQuatD::AxisAngle({ 0, -1, 0 }, ElbowFlex).ToMatrix();
				AnatFromMatrix(JS, ThoraxT * RUpper, AS);
				AnatFromMatrix(JW, RFore.Transposed() * RHand, AW);
				return Elbow;
			};
			const auto Discomfort = [&](const FJointSpec& J, const double A[3])
			{
				double C = 0.0;
				for (int K = 0; K < J.NumAxes; ++K)
				{
					const double Mid = 0.5 * (J.Axis[K].RomLoRad + J.Axis[K].RomHiRad);
					const double Half = 0.5 * (J.Axis[K].RomHiRad - J.Axis[K].RomLoRad);
					const double X = (A[K] - Mid) / Half;
					C += X * X * X * X + (std::fabs(X) > 1.0 ? 100.0 * (std::fabs(X) - 1.0) : 0.0);
				}
				return C;
			};
			const auto Cost = [&](double Phi)
			{
				FMat3 RUpper, RFore;
				double AS[3], AW[3];
				const FVec3 Elbow = Solve(Phi, RUpper, RFore, AS, AW);
				const double Height = (Elbow.Z - Shoulder.Z) / Lu;
				const double Out = Y * (Elbow.Y - Shoulder.Y) / Lu;
				return Discomfort(JS, AS) + Discomfort(JW, AW) - ElbowUp * (Height + Out);
			};
			double BestPhi = 0.0, BestCost = 1.0e300;
			for (int K = 0; K < 36; ++K)
			{
				const double Phi = K * (2.0 * DaBike::KPi / 36.0);
				const double C = Cost(Phi);
				if (C < BestCost)
				{
					BestCost = C;
					BestPhi = Phi;
				}
			}
			for (double Step = Deg(5.0); Step > Deg(0.2); Step *= 0.5)
			{
				const double CL = Cost(BestPhi - Step), CR = Cost(BestPhi + Step);
				if (CL < BestCost) { BestCost = CL; BestPhi -= Step; }
				else if (CR < BestCost) { BestCost = CR; BestPhi += Step; }
			}
			FMat3 RUpper, RFore;
			double AS[3], AW[3];
			Solve(BestPhi, RUpper, RFore, AS, AW);
			Cmd.Target[Idx(Ua)] = { AS[0], AS[1], AS[2] };
			Cmd.Target[Idx(Fa)] = { ElbowFlex, 0.0, 0.0 };
			Cmd.Target[Idx(Ha)] = { AW[0], AW[1], AW[2] };
		}

		// ---- Keep every target inside the joint's range ----
		for (int I = 1; I < KNumSeg; ++I)
		{
			const FJointSpec& J = M.Joints[I];
			for (int K = 0; K < J.NumAxes; ++K)
			{
				Cmd.Target[I][K] = std::clamp(Cmd.Target[I][K], J.Axis[K].RomLoRad, J.Axis[K].RomHiRad);
			}
		}

		// ---- The planned pose, from the clamped targets (also used to place the rider) ----
		for (int I = 1; I < KNumSeg; ++I)
		{
			const ESeg Seg = static_cast<ESeg>(I);
			const FJointSpec& J = M.Joints[I];
			const FQuatD Joint = J.NumAxes == 1
				? FQuatD::AxisAngle(Bodies[I].Axis, Cmd.Target[I][0] / J.Axis[0].Sign)
				: JointRotationFromAnatomical(M, Seg, Cmd.Target[I].data());
			Chain(Seg, Joint);
		}
		for (int I = 0; I < KNumSeg; ++I)
		{
			Pose.Rot[I] = R[I];
			Pose.Pos[I] = P[I];
		}

		// ---- Feed-forward: what the muscles must hold in the planned pose ----
		// Loads on the environment: boots on the pegs carry the body the seat does not;
		// hands push and steer the bars.
		const double SeatShare = Style.SeatShare * (1.0 - St);
		const double LeanSplit = std::clamp(0.5 + 0.5 * S.Lean, 0.0, 1.0);   // more on the left peg when leaning left
		const FVec3 PegLoad[2] = {
			GF * (M.TotalMassKg * (1.0 - SeatShare) * LeanSplit),
			GF * (M.TotalMassKg * (1.0 - SeatShare) * (1.0 - LeanSplit)) };
		const FVec3 PegPoint[2] = { PegC[0], PegC[1] };
		FVec3 BarLoad[2];
		FVec3 BarPoint[2];
		for (int Side = 0; Side < 2; ++Side)
		{
			const double SteerSign = Side == 0 ? -1.0 : 1.0;   // bars left: left grip back, right forward
			BarLoad[Side] = FVec3{ 1, 0, 0 } * (S.BarPush * Style.PushForceN + SteerSign * S.Steer * Style.SteerForceN);
			FVec3 Cw, Aw, Refw;
			In.Contacts->GripWorld(Side, *In.Link, *In.Kin, Cw, Aw, Refw);
			BarPoint[Side] = FRt * (Cw - FK.Pos);
		}
		for (int I = 1; I < KNumSeg; ++I)
		{
			FVec3 Tau;
			const FVec3 Pj = P[I];
			// Gravity (as felt) on everything distal of the joint.
			for (int K = I; K < KNumSeg; ++K)
			{
				int A = K;
				while (A > I)
				{
					A = Bodies[A].Parent;
				}
				if (A != I)
				{
					continue;
				}
				const FVec3 Ck = P[K] + R[K].Rotate(Bodies[K].Com);
				Tau -= Cross(Ck - Pj, GF * Bodies[K].Mass);
			}
			// Loads the distal chain puts on the bike.
			const auto IsDistal = [&](ESeg E)
			{
				int A = Idx(E);
				while (A > I)
				{
					A = Bodies[A].Parent;
				}
				return A == I;
			};
			for (int Side = 0; Side < 2; ++Side)
			{
				if (IsDistal(Side == 0 ? ESeg::FootL : ESeg::FootR))
				{
					Tau += Cross(PegPoint[Side] - Pj, PegLoad[Side]);
				}
				if (IsDistal(Side == 0 ? ESeg::HandL : ESeg::HandR))
				{
					Tau += Cross(BarPoint[Side] - Pj, BarLoad[Side]);
				}
			}
			// Into anatomical generalised forces at the planned angles.
			const FJointSpec& J = M.Joints[I];
			if (J.NumAxes == 1)
			{
				const FVec3 AxisF = R[I].Rotate(Bodies[I].Axis);
				Cmd.Feedforward[I] = { J.Axis[0].Sign * Dot(AxisF, Tau), 0.0, 0.0 };
			}
			else
			{
				const FVec3 TauChild = R[I].Conjugate().Rotate(Tau);
				const FMat3 JointRot = (R[Bodies[I].Parent].Conjugate() * R[I]).ToMatrix();
				double Coords[3];
				JointCoords(J, JointRot, Coords);
				const FMat3 Jac = JointRateJacobianChild(J.Param, Coords);
				const FVec3 QE = Jac.Transposed() * TauChild;
				Cmd.Feedforward[I] = { J.Axis[0].Sign * QE.X, J.Axis[1].Sign * QE.Y, J.Axis[2].Sign * QE.Z };
			}
		}

		// ---- Effort: co-contraction per joint group, grip squeeze ----
		const double Legs = Lerp(Style.LegActSeated, Style.LegActStanding, St);
		const double Arms = Lerp(Style.ArmActSeated, Style.ArmActStanding, St);
		for (int I = 1; I < KNumSeg; ++I)
		{
			double Act = Style.TrunkAct;
			switch (static_cast<ESeg>(I))
			{
			case ESeg::Head: Act = Style.NeckAct; break;
			case ESeg::UpperArmL: case ESeg::ForearmL: case ESeg::HandL:
			case ESeg::UpperArmR: case ESeg::ForearmR: case ESeg::HandR: Act = Arms; break;
			case ESeg::ThighL: case ESeg::ShankL: case ESeg::FootL:
			case ESeg::ThighR: case ESeg::ShankR: case ESeg::FootR: Act = Legs; break;
			default: break;
			}
			Cmd.Activation[I] = Intent.bBrace ? std::max(Act, Style.BraceAct) : Act;
		}
		const double GripFrac = Intent.bBrace ? Style.GripBracedFrac : Style.GripRelaxedFrac;
		Out.Drive.GripForceN[0] = GripFrac * In.Contacts->Spec.GripMaxVoluntaryN;
		Out.Drive.GripForceN[1] = GripFrac * In.Contacts->Spec.GripMaxVoluntaryN;
	}
}
