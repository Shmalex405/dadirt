// DamperValve.cpp — needle, poppet and the valve's flow equilibrium.
// See DamperValve.h and docs/bike/Suspension.md section 5.

#include "Bike/Suspension/DamperValve.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension::ValveDetail
{
	/** Root finding: Illinois (regula falsi that halves the stale end's weight), which keeps
	 *  the bracket like bisection but converges superlinearly. Stop at a relative bracket
	 *  width of 1e-10 (forces to 1e-10, far below anything measured). Numerical. */
	constexpr int KRootSteps = 100;
	constexpr double KRootRelTol = 1.0e-10;

	/** Root of an increasing F on [Lo, Hi] with F(Lo) <= 0 <= F(Hi). */
	template <typename TFunc>
	double SolveIllinois(TFunc&& F, double Lo, double Hi, double FLo, double FHi)
	{
		if (FLo >= 0.0)
		{
			return Lo;
		}
		if (FHi <= 0.0)
		{
			return Hi;
		}
		int Side = 0;
		double X = Lo;
		for (int I = 0; I < KRootSteps && Hi - Lo > KRootRelTol * std::fabs(Hi); ++I)
		{
			X = (Lo * FHi - Hi * FLo) / (FHi - FLo);
			if (!(X > Lo && X < Hi))
			{
				X = 0.5 * (Lo + Hi);
			}
			const double FX = F(X);
			if (FX == 0.0)
			{
				return X;
			}
			if (FX < 0.0)
			{
				Lo = X;
				FLo = FX;
				if (Side == -1)
				{
					FHi *= 0.5;
				}
				Side = -1;
			}
			else
			{
				Hi = X;
				FHi = FX;
				if (Side == 1)
				{
					FLo *= 0.5;
				}
				Side = 1;
			}
		}
		return 0.5 * (Lo + Hi);
	}
	/** The largest pressure drop a valve is asked for before it is called locked:
	 *  10 GPa, far above anything a damper seal survives (~50 MPa). Numerical. */
	constexpr double KLockPressurePa = 1.0e10;

	/** Flow through "ports in series with a curtain whose lift depends on the pressure
	 *  across it", at a total drop Dp. Solves Dpc + port loss(curtain flow(Dpc)) = Dp. */
	template <typename TLiftFn>
	double SeriesCurtainFlow(const FFlowLaw& Ports, double CurtainPerimeterM, double LandWidthM, double CurtainCd,
		const FOilProps& Oil, TLiftFn&& LiftFor, double Dp, double& OutDpc, double& OutLift)
	{
		OutDpc = 0.0;
		OutLift = 0.0;
		if (Ports.bClosed || !(Dp > 0.0))
		{
			return 0.0;
		}
		const auto CurtainFlow = [&](double Dpc, double& Lift) -> double
		{
			Lift = LiftFor(Dpc);
			if (!(Lift > 0.0))
			{
				return 0.0;
			}
			return RestrictionLaw(SlotGap(CurtainPerimeterM, Lift, LandWidthM, CurtainCd), Oil).FlowFor(Dpc);
		};
		const auto Residual = [&](double Dpc)
		{
			double Lift = 0.0;
			return Dpc + Ports.PressureFor(CurtainFlow(Dpc, Lift)) - Dp;
		};
		OutDpc = SolveIllinois(Residual, 0.0, Dp, -Dp, Residual(Dp));
		return CurtainFlow(OutDpc, OutLift);
	}
}

namespace DaBike::Suspension
{
	double FNeedleSpec::AreaAt(double ClicksOut) const
	{
		const double Z = TravelAt(Clamp(ClicksOut, 0.0, static_cast<double>(MaxClicks)));
		const double S = Z * std::sin(HalfAngleRad);                // gap normal to the cone
		const double Annulus = KPi * S * (JetDiameterM - S * std::cos(HalfAngleRad));
		return Clamp(Annulus, 0.0, 0.25 * KPi * JetDiameterM * JetDiameterM);
	}

	FRestriction FNeedleSpec::RestrictionAt(double ClicksOut) const
	{
		FRestriction R;
		const double A = AreaAt(ClicksOut);
		if (!(A > 0.0))
		{
			return R;
		}
		const double Gap = TravelAt(Clamp(ClicksOut, 0.0, static_cast<double>(MaxClicks))) * std::sin(HalfAngleRad);
		R.AreaM2 = A;
		R.HydraulicDiameterM = std::min(2.0 * Gap, JetDiameterM);   // an annular gap until the jet itself limits
		R.LengthM = LandLengthM;
		R.PoiseuilleNumber = KPoiseuilleSlot;
		R.DischargeCoeff = Cd;
		return R;
	}

	double FPoppetSpec::PreloadAt(double TurnsOut) const
	{
		if (!bAdjustable)
		{
			return SpringPreloadN;
		}
		const double Turns = Clamp(TurnsOut, 0.0, AdjusterMaxTurns);
		return SpringPreloadN + SpringRateNPerM * (AdjusterMaxTurns - Turns) * AdjusterPitchM;
	}

	double FPoppetSpec::LiftAt(double PressurePa, double TurnsOut) const
	{
		const double Force = PressurePa * 0.25 * KPi * PressureDiameterM * PressureDiameterM - PreloadAt(TurnsOut);
		if (!(Force > 0.0))
		{
			return 0.0;
		}
		return SpringRateNPerM > 0.0 ? std::min(MaxLiftM, Force / SpringRateNPerM) : MaxLiftM;
	}

	void FValve::Derive()
	{
		CompressionStack = FShimStack();
		ReboundStack = FShimStack();
		if (Spec.Compression.bStack)
		{
			CompressionStack.Spec = Spec.Compression.StackPath.Stack;
			CompressionStack.Derive();
		}
		if (Spec.Rebound.bStack)
		{
			ReboundStack.Spec = Spec.Rebound.StackPath.Stack;
			ReboundStack.Derive();
		}
		ClicksOut = Spec.bNeedle ? Spec.Needle.StandardClicks : 0.0;
		PoppetTurnsOut = Spec.Compression.bPoppet && Spec.Compression.Poppet.bAdjustable ? Spec.Compression.Poppet.AdjusterStandardTurns
			: (Spec.Rebound.bPoppet && Spec.Rebound.Poppet.bAdjustable ? Spec.Rebound.Poppet.AdjusterStandardTurns : 0.0);
	}

	FValveFlow FValve::Solve(bool bCompression, double FlowM3s, const FOilProps& Oil) const
	{
		using namespace ValveDetail;
		FValveFlow Out;
		if (!(FlowM3s > 0.0))
		{
			return Out;
		}
		const FValveDirectionSpec& Dir = bCompression ? Spec.Compression : Spec.Rebound;
		const FShimStack& Stack = bCompression ? CompressionStack : ReboundStack;
		const FFlowLaw Fixed = RestrictionLaw(Spec.FixedBleed, Oil);
		const FFlowLaw Needle = Spec.bNeedle ? RestrictionLaw(Spec.Needle.RestrictionAt(ClicksOut), Oil) : FFlowLaw{};
		const FFlowLaw Ports = Dir.bStack ? RestrictionLaw(Dir.StackPath.Ports, Oil) : FFlowLaw{};
		const FFlowLaw Passage = Dir.bPoppet ? RestrictionLaw(Dir.Poppet.Passage, Oil) : FFlowLaw{};
		const double StackPerimeter = Dir.StackPath.Stack.WindowFraction * KPi * Dir.StackPath.Stack.SeatDiameterM;
		const double PoppetPerimeter = KPi * Dir.Poppet.SeatDiameterM;
		const double Turns = PoppetTurnsOut;

		const auto Evaluate = [&](double Dp, FValveFlow& F) -> double
		{
			F.PressurePa = Dp;
			F.BleedFlowM3s = Fixed.FlowFor(Dp) + Needle.FlowFor(Dp);
			F.StackFlowM3s = Dir.bStack
				? SeriesCurtainFlow(Ports, StackPerimeter, Dir.StackPath.Stack.SeatLandWidthM, Dir.StackPath.CurtainCd, Oil,
					[&Stack](double P) { return Stack.LiftAt(P); }, Dp, F.StackPressurePa, F.StackLiftM)
				: 0.0;
			double PoppetDp = 0.0;
			F.PoppetFlowM3s = Dir.bPoppet
				? SeriesCurtainFlow(Passage, PoppetPerimeter, Dir.Poppet.LandWidthM, Dir.Poppet.Cd, Oil,
					[&Dir, Turns](double P) { return Dir.Poppet.LiftAt(P, Turns); }, Dp, PoppetDp, F.PoppetLiftM)
				: 0.0;
			return F.BleedFlowM3s + F.StackFlowM3s + F.PoppetFlowM3s;
		};

		double Hi = 1.0e4;
		while (Evaluate(Hi, Out) < FlowM3s && Hi < KLockPressurePa)
		{
			Hi *= 4.0;
		}
		if (Evaluate(Hi, Out) < FlowM3s)
		{
			Out.bLocked = true;
			return Out;
		}
		FValveFlow Scratch;
		const double Dp = SolveIllinois([&](double P) { return Evaluate(P, Scratch) - FlowM3s; }, 0.0, Hi, -FlowM3s, Evaluate(Hi, Scratch) - FlowM3s);
		Evaluate(Dp, Out);
		return Out;
	}
}
