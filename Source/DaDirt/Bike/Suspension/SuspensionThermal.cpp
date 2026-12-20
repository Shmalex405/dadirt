// SuspensionThermal.cpp — lumped heat balance of a fork leg or shock.
// See SuspensionThermal.h and docs/bike/Suspension.md section 9.

#include "Bike/Suspension/SuspensionThermal.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension
{
	double SurfaceHeatTransferCoeff(double DiameterM, double AirSpeedMs, double SurfaceK, double AmbientK, double Emissivity)
	{
		const double Pr = KAirPrandtl;
		// Forced: Churchill & Bernstein (1977), valid for Re Pr > 0.2 (Incropera eq. 7.54).
		const double Re = std::max(0.0, AirSpeedMs) * DiameterM / KAirKinematicViscosity;
		const double NuForced = 0.3 + 0.62 * std::sqrt(Re) * std::cbrt(Pr) / std::pow(1.0 + std::pow(0.4 / Pr, 2.0 / 3.0), 0.25)
			* std::pow(1.0 + std::pow(Re / 282000.0, 5.0 / 8.0), 4.0 / 5.0);
		// Natural: Churchill & Chu (1975), horizontal cylinder (Incropera eq. 9.34).
		const double FilmK = 0.5 * (SurfaceK + AmbientK);
		const double Alpha = KAirKinematicViscosity / Pr;
		const double Ra = KGravity * (1.0 / FilmK) * std::fabs(SurfaceK - AmbientK) * std::pow(DiameterM, 3) / (KAirKinematicViscosity * Alpha);
		const double NuNatural = Square(0.60 + 0.387 * std::pow(Ra, 1.0 / 6.0) / std::pow(1.0 + std::pow(0.559 / Pr, 9.0 / 16.0), 8.0 / 27.0));
		// Mixed: Nu^3 = Nu_F^3 + Nu_N^3 (Churchill 1977, cross-flow assisting).
		const double Nu = std::cbrt(NuForced * NuForced * NuForced + NuNatural * NuNatural * NuNatural);
		const double HConv = Nu * KAirConductivity / DiameterM;
		// Radiation to surroundings at ambient, linearised.
		const double HRad = Emissivity * KStefanBoltzmann * (SurfaceK * SurfaceK + AmbientK * AmbientK) * (SurfaceK + AmbientK);
		return HConv + HRad;
	}

	double ThermalCapacity(const FThermalSpec& Spec, double OilDensityKgM3, double OilCp)
	{
		return Spec.OilVolumeM3 * OilDensityKgM3 * OilCp + Spec.AluminiumMassKg * KAluminiumCp + Spec.SteelMassKg * KSteelCp;
	}

	double ThermalStep(const FThermalSpec& Spec, double CapacityJPerK, double TempK, double HeatW,
		double AmbientK, double RoadSpeedMs, double Dt)
	{
		const double Area = KPi * Spec.CoolingDiameterM * Spec.CoolingLengthM;
		const double H = SurfaceHeatTransferCoeff(Spec.CoolingDiameterM, Spec.AirflowFraction * RoadSpeedMs, TempK, AmbientK, Spec.Emissivity);
		const double HA = H * Area;
		const double Equilibrium = AmbientK + HeatW / HA;
		return Equilibrium + (TempK - Equilibrium) * std::exp(-HA * Dt / CapacityJPerK);
	}
}
