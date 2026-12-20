// SuspensionThermal.h — how hot the damper oil gets.
//
// Every joule of damping work turns into heat in the oil. The unit (oil plus
// the metal in contact with it) is one lumped heat capacity, warmed by the
// damping power and cooled from its outside surface: forced convection from the
// airflow past it (Churchill-Bernstein, a cylinder in cross-flow), natural
// convection when stopped (Churchill-Chu), combined as Churchill recommends,
// plus radiation. Hotter oil is thinner (SuspensionOil.h), so damping fades
// through a long moto: the damperheat bench shows it.
//
// docs/bike/Suspension.md section 9.

#pragma once

#include "Bike/Common/BikeCommon.h"

namespace DaBike::Suspension
{
	// Material and air properties (Incropera, DeWitt et al., Fundamentals of Heat and Mass
	// Transfer, 6th ed.): Table A.1 cp of aluminium alloy 2024-T6 875, plain carbon steel 434
	// J/(kg K); Table A.4 air at 300 K: k 0.0263 W/(m K), nu 15.89e-6 m^2/s, Pr 0.707;
	// Table A.11 anodised aluminium emissivity 0.82. [handbook]
	inline constexpr double KAluminiumCp = 875.0;
	inline constexpr double KSteelCp = 434.0;
	inline constexpr double KAirConductivity = 0.0263;
	inline constexpr double KAirKinematicViscosity = 15.89e-6;
	inline constexpr double KAirPrandtl = 0.707;
	inline constexpr double KAnodisedEmissivity = 0.82;
	inline constexpr double KStefanBoltzmann = 5.670374419e-8;   // W/(m^2 K^4), CODATA 2018

	struct FThermalSpec
	{
		double OilVolumeM3 = 0.0;             // all the oil in the unit
		double AluminiumMassKg = 0.0;         // metal in good contact with the oil
		double SteelMassKg = 0.0;
		double CoolingDiameterM = 0.0;        // outside diameter of the body in the airflow
		double CoolingLengthM = 0.0;          // its exposed length
		double Emissivity = KAnodisedEmissivity;
		double AirflowFraction = 1.0;         // share of the road speed that reaches it
	};

	/** Heat transfer coefficient (convection + radiation) of a cylinder at SurfaceK in air
	 *  at AmbientK moving across it at AirSpeedMs. W/(m^2 K). */
	double SurfaceHeatTransferCoeff(double DiameterM, double AirSpeedMs, double SurfaceK, double AmbientK, double Emissivity);

	/** J/K: oil (at its density and specific heat) plus the metal. */
	double ThermalCapacity(const FThermalSpec& Spec, double OilDensityKgM3, double OilCp);

	/** Advance the temperature by Dt with heat input HeatW, exactly for a linearised
	 *  loss (an exponential approach), so any step size is stable. */
	double ThermalStep(const FThermalSpec& Spec, double CapacityJPerK, double TempK, double HeatW,
		double AmbientK, double RoadSpeedMs, double Dt);
}
