// Damper.cpp — flows, pressures, the speed/temperature tables, cavitation.
// See Damper.h and docs/bike/Suspension.md section 6.

#include "Bike/Suspension/Damper.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension
{
	double FDamper::TableSpeed(int I)
	{
		const double U = std::log(1.0 + KTableVMax / KTableV0) * I / (KNumSpeeds - 1);
		return KTableV0 * (std::exp(U) - 1.0);
	}

	void FDamper::Derive()
	{
		Oil.Spec = Spec.Oil;
		Oil.Derive();
		PistonAreaM2 = 0.25 * KPi * Spec.BoreM * Spec.BoreM;
		RodAreaM2 = 0.25 * KPi * Spec.RodDiameterM * Spec.RodDiameterM;
		AnnulusAreaM2 = PistonAreaM2 - RodAreaM2;
		Piston.Spec = Spec.Piston;
		Piston.Derive();
		Base.Spec = Spec.Base;
		Base.Derive();
		BuildTables();
	}

	void FDamper::SetClickers(double PistonClicksOut, double BaseClicksOut, double BaseTurnsOut)
	{
		Piston.ClicksOut = PistonClicksOut;
		Base.ClicksOut = BaseClicksOut;
		Base.PoppetTurnsOut = BaseTurnsOut;
		BuildTables();
	}

	void FDamper::SolveDrops(double V, double TempK, double& OutPistonPa, double& OutBasePa) const
	{
		const FOilProps P = Oil.PropsAt(TempK);
		const bool bCompression = V > 0.0;
		const double S = std::fabs(V);
		OutPistonPa = Piston.Solve(bCompression, AnnulusAreaM2 * S, P).PressurePa;
		OutBasePa = Base.Solve(bCompression, RodAreaM2 * S, P).PressurePa;
	}

	void FDamper::BuildTables()
	{
		TableTempK.assign(KNumTemps, 0.0);
		TableNu.assign(KNumTemps, 0.0);
		for (int Dir = 0; Dir < 2; ++Dir)
		{
			PistonDrop[Dir].assign(static_cast<size_t>(KNumTemps) * KNumSpeeds, 0.0);
			BaseDrop[Dir].assign(static_cast<size_t>(KNumTemps) * KNumSpeeds, 0.0);
		}
		for (int T = 0; T < KNumTemps; ++T)
		{
			TableTempK[T] = KTableTMinK + KTableTStepK * T;
			TableNu[T] = Oil.KinematicViscosityAt(TableTempK[T]);
			for (int I = 1; I < KNumSpeeds; ++I)
			{
				const double V = TableSpeed(I);
				for (int Dir = 0; Dir < 2; ++Dir)
				{
					double Dp = 0.0, Db = 0.0;
					SolveDrops(Dir == 0 ? V : -V, TableTempK[T], Dp, Db);
					PistonDrop[Dir][static_cast<size_t>(T) * KNumSpeeds + I] = Dp;
					BaseDrop[Dir][static_cast<size_t>(T) * KNumSpeeds + I] = Db;
				}
			}
		}
	}

	FDamper::FTempWeight FDamper::TempWeightAt(double TempK) const
	{
		// Between two table temperatures each pressure drop is taken as a power of the
		// viscosity, dp ~ nu^a, with a fixed by the two nodes. A bleed's laminar loss is
		// a = 1, an inertial loss a = 0, a lifting shim's viscous curtain a ~ 1/4; a local
		// power law follows all of them.
		FTempWeight W;
		const double Ft = (TempK - KTableTMinK) / KTableTStepK;
		W.T0 = static_cast<int>(Clamp(std::floor(Ft), 0.0, KNumTemps - 2.0));
		const double Nu = Oil.KinematicViscosityAt(Clamp(TempK, TableTempK[0], TableTempK[KNumTemps - 1]));
		W.Weight = std::log(Nu / TableNu[W.T0]) / std::log(TableNu[W.T0 + 1] / TableNu[W.T0]);
		return W;
	}

	double FDamper::TableDrop(const std::vector<double>& Tab, const FTempWeight& W, double Speed) const
	{
		if (!(Speed > 0.0))
		{
			return 0.0;
		}
		// Past the table's top speed every path is port-limited: dp ~ v^2.
		const double S = std::min(Speed, KTableVMax);
		const double Beyond = Speed > KTableVMax ? Square(Speed / KTableVMax) : 1.0;
		// Speed: invert v = V0 (e^u - 1), then linear between nodes (dense where curves bend).
		const double Fi = std::log(1.0 + S / KTableV0) / std::log(1.0 + KTableVMax / KTableV0) * (KNumSpeeds - 1);
		const int I0 = std::min(KNumSpeeds - 2, static_cast<int>(Fi));
		const double V0 = TableSpeed(I0);
		const double Tv = Clamp((S - V0) / (TableSpeed(I0 + 1) - V0), 0.0, 1.0);
		const size_t R0 = static_cast<size_t>(W.T0) * KNumSpeeds;
		const size_t R1 = static_cast<size_t>(W.T0 + 1) * KNumSpeeds;
		const double A = Tab[R0 + I0] + Tv * (Tab[R0 + I0 + 1] - Tab[R0 + I0]);
		const double B = Tab[R1 + I0] + Tv * (Tab[R1 + I0 + 1] - Tab[R1 + I0]);
		const double Dp = (A > 0.0 && B > 0.0) ? A * std::pow(B / A, W.Weight) : A + W.Weight * (B - A);
		return Dp * Beyond;
	}

	void FDamper::DropsAt(double V, double TempK, double& OutPistonPa, double& OutBasePa) const
	{
		OutPistonPa = 0.0;
		OutBasePa = 0.0;
		if (!(std::fabs(V) > 0.0) || TableTempK.empty())
		{
			return;
		}
		const int Dir = V > 0.0 ? 0 : 1;
		const FTempWeight W = TempWeightAt(TempK);
		OutPistonPa = TableDrop(PistonDrop[Dir], W, std::fabs(V));
		OutBasePa = TableDrop(BaseDrop[Dir], W, std::fabs(V));
	}

	FDamperForce FDamper::ForceFromDrops(double V, double PistonDropPa, double BaseDropPa, double ReservoirPa, double OutsidePa) const
	{
		FDamperForce F;
		F.PistonDropPa = PistonDropPa;
		F.BaseDropPa = BaseDropPa;
		const double Floor = Spec.VapourPressurePa;
		double Pc = ReservoirPa;
		double Pr = ReservoirPa;
		if (V > 0.0)
		{
			// Compressing: the compression chamber is pushed above the reservoir by the base
			// valve; the rebound chamber sits below it by the piston valve.
			Pc = ReservoirPa + BaseDropPa;
			Pr = Pc - PistonDropPa;
			F.LowSidePa = Pr;
			if (Pr < Floor)
			{
				Pr = Floor;
				F.bCavitating = true;
			}
		}
		else if (V < 0.0)
		{
			// Rebounding: the rod's volume is drawn back from the reservoir through the
			// base check, so the compression chamber falls below the reservoir.
			Pc = ReservoirPa - BaseDropPa;
			F.LowSidePa = Pc;
			if (Pc < Floor)
			{
				Pc = Floor;
				F.bCavitating = true;
			}
			Pr = Pc + PistonDropPa;
		}
		else
		{
			F.LowSidePa = ReservoirPa;
		}
		F.CompressionChamberPa = Pc;
		F.ReboundChamberPa = Pr;
		F.GasReleaseMarginPa = F.LowSidePa - Spec.Oil.GasReleasePressurePa;
		F.TotalN = (Pc - Pr) * AnnulusAreaM2 + (Pc - OutsidePa) * RodAreaM2;
		F.ReservoirN = (ReservoirPa - OutsidePa) * RodAreaM2;
		F.DampingN = F.TotalN - F.ReservoirN;
		F.PowerW = std::max(0.0, F.DampingN * V);
		return F;
	}

	FDamperForce FDamper::Force(double V, double TempK, double ReservoirPa, double OutsidePa) const
	{
		double Dp = 0.0, Db = 0.0;
		DropsAt(V, TempK, Dp, Db);
		FDamperForce F = ForceFromDrops(V, Dp, Db, ReservoirPa, OutsidePa);
		if (F.bCavitating && V > 0.0)
		{
			// The shaft side has broken: it holds only vapour, so the piston passes what the
			// drop down to that pressure lets through, and the rest of the swept volume
			// leaves through the base valve, raising the compression chamber. Split the
			// flow: A_piston v = A_annulus u_P + A_rod u_B (u: equivalent table speeds) with
			// p_c = floor + dp_P(u_P) = p_res + dp_B(u_B). The residual rises with u_P.
			const FTempWeight W = TempWeightAt(TempK);
			const double Floor = Spec.VapourPressurePa;
			const double Swept = PistonAreaM2 * V;
			const auto Residual = [&](double Up)
			{
				const double Ub = (Swept - AnnulusAreaM2 * Up) / RodAreaM2;
				return Floor + TableDrop(PistonDrop[0], W, Up) - ReservoirPa - TableDrop(BaseDrop[0], W, Ub);
			};
			const double Up = SolveBisect(Residual, 0.0, V, V * 1.0e-9, 60);
			const double Ub = (Swept - AnnulusAreaM2 * Up) / RodAreaM2;
			const double Pc = ReservoirPa + TableDrop(BaseDrop[0], W, Ub);
			F.PistonDropPa = Pc - Floor;
			F.BaseDropPa = Pc - ReservoirPa;
			F.CompressionChamberPa = Pc;
			F.ReboundChamberPa = Floor;
			F.TotalN = (Pc - Floor) * AnnulusAreaM2 + (Pc - OutsidePa) * RodAreaM2;
			F.DampingN = F.TotalN - F.ReservoirN;
			F.PowerW = std::max(0.0, F.DampingN * V);
		}
		return F;
	}
}
