// SuspensionOil.h — the oil inside a damper, and how it flows through a hole.
//
// Two things every damper part needs:
//   1. The oil's properties at a temperature: density, and viscosity from the
//      ASTM D341 (Walther) line through two published data-sheet points.
//   2. The pressure an orifice needs to pass a flow. One law for every hole in
//      the suspension (ports, bleeds, needle jets, the gap under a lifted shim,
//      the bottoming cone): a viscous (laminar) loss plus an inertial (turbulent)
//      loss in series,  dp = Linear Q + Quad Q^2.  At tiny flow the linear term
//      wins (the hole behaves like a bleed, force proportional to speed); at
//      large flow the square term wins (classical orifice, force with speed^2).
//
// Physics and sources: docs/bike/Suspension.md sections 2 and 3.

#pragma once

#include "Bike/Common/BikeCommon.h"

namespace DaBike::Suspension
{
	// ---------------------------------------------------------------------
	// Constants of orifice hydraulics (sources in Suspension.md section 3)
	// ---------------------------------------------------------------------

	/** Sharp-edged orifice discharge coefficient at high Reynolds number:
	 *  pi / (pi + 2) = 0.611, the Kirchhoff/von Mises free-streamline result,
	 *  measured 0.60-0.62 for sharp-edged holes (Merritt 1967, sec. 3.4). [handbook] */
	inline constexpr double KSharpEdgeCd = KPi / (KPi + 2.0);

	/** Laminar orifice coefficient: Cd = delta * sqrt(Re) at low Reynolds number,
	 *  delta = 0.2 (Merritt, Hydraulic Control Systems, 1967, sec. 3.4, after Wuest). [handbook] */
	inline constexpr double KLaminarOrificeDelta = 0.2;

	/** Poiseuille numbers f*Re for fully developed laminar duct flow (Shah & London 1978):
	 *  64 for a round hole, 96 for the gap between two parallel plates. [handbook] */
	inline constexpr double KPoiseuilleRound = 64.0;
	inline constexpr double KPoiseuilleSlot = 96.0;

	/** Discharge coefficients fitted to a measured motocross-type 50 mm shock
	 *  (Schickhofer et al. 2023, arXiv 2312.17175, Table 2): the entry into the
	 *  piston's ports ("constriction") and the curtain under the shims ("valve"),
	 *  per direction, and bleeds. Inside the 0.6-0.7 range Dixon gives for
	 *  damper valves except the rebound ports. [paper] */
	inline constexpr double KPortCdCompression = 0.5;
	inline constexpr double KPortCdRebound = 0.34;
	inline constexpr double KValveCdCompression = 0.7;
	inline constexpr double KValveCdRebound = 0.5;
	inline constexpr double KBleedCd = 0.6;

	/** Oil as a data sheet gives it. Defaults: the oil the YZ250F manual names. */
	struct FOilSpec
	{
		const char* Name = "Yamaha Suspension Oil S1 (KYB 01)";
		// The 2024 YZ250F Owner's Service Manual (p.53) names "Yamaha Suspension Oil S1"
		// for both chambers of the fork. S1 is sold as KYB 01; KYB 01 viscosities from the
		// fork-oil comparison chart (transalpclub.nl, "voorvork olie dikte vergelijk", VI 150):
		double Viscosity40cSt = 15.6;              // mm^2/s at 40 C   [catalogue, third-party chart, confirm on a KYB sheet]
		double Viscosity100cSt = 3.45;             // mm^2/s at 100 C  [catalogue, third-party chart, confirm]
		double Density15KgM3 = 845.0;              // kg/m^3 at 15 C. Light mineral fork oils: Motul Factory Line 2.5W 834 kg/m^3 at 20 C (Motul data sheet) [typical, confirm]
		double ThermalExpansionPerK = 7.0e-4;      // 1/K, volumetric, light mineral oil (ASTM D1250 tables, 0.0006-0.0008) [handbook]
		double SpecificHeatJPerKgK = 1.95e3;       // J/(kg K), mineral oil 1.8-2.1 kJ/(kg K) at 0-100 C (Incropera Table A.5, engine oil) [handbook]
		/** Absolute pressure below which dissolved air comes out of the oil. Oil bled at
		 *  atmospheric pressure is saturated with air at 1 atm (about 9 % by volume,
		 *  Bunsen coefficient ~0.09); gas leaves solution once the local pressure falls
		 *  below that (Totten, Handbook of Hydraulic Fluid Technology, ch. 6). Mineral
		 *  oil's vapour pressure (< 1 Pa) is far lower, so release, not boiling, is the
		 *  limit that matters. [handbook] */
		double GasReleasePressurePa = KAtmPa;
	};

	/** Properties at one temperature, what the flow laws take. */
	struct FOilProps
	{
		double DensityKgM3 = 0.0;
		double KinematicViscosityM2s = 0.0;
		double DynamicViscosityPas = 0.0;
	};

	/** The oil with its Walther (ASTM D341) line fitted to the two data-sheet points. */
	struct FOil
	{
		FOilSpec Spec;
		double WaltherA = 0.0;                     // log10 log10 Z = A - B log10 T  (T in K, Z from viscosity in cSt)
		double WaltherB = 0.0;

		void Derive();
		/** m^2/s */
		double KinematicViscosityAt(double TempK) const;
		/** kg/m^3 */
		double DensityAt(double TempK) const;
		FOilProps PropsAt(double TempK) const;
	};

	// ---------------------------------------------------------------------
	// Flow through a restriction
	// ---------------------------------------------------------------------

	/** One hole or gap, by its geometry. A port, a bleed jet, a needle's annular
	 *  gap, the curtain under a lifted shim: all the same law. */
	struct FRestriction
	{
		double AreaM2 = 0.0;                       // smallest flow area
		double HydraulicDiameterM = 0.0;           // 4 A / wetted perimeter (2 x gap for a slot)
		double LengthM = 0.0;                      // along the flow (0 for a sharp-edged hole)
		double PoiseuilleNumber = KPoiseuilleRound;
		double DischargeCoeff = KSharpEdgeCd;      // at high Reynolds number
	};

	/** dp = Linear Q + Quad Q^2, the two losses of a restriction at one oil state. */
	struct FFlowLaw
	{
		/** A closed passage: no flow at any pressure. */
		bool bClosed = true;
		double LinearPaSPerM3 = 0.0;               // viscous: Poiseuille over the length + laminar orifice entry
		double QuadPaS2PerM6 = 0.0;                // inertial: rho / (2 Cd^2 A^2)

		/** Pressure drop for a flow Q >= 0 (an open law only). */
		double PressureFor(double FlowM3s) const { return FlowM3s * (LinearPaSPerM3 + QuadPaS2PerM6 * FlowM3s); }
		/** Flow for a pressure drop dP >= 0; zero through a closed law. */
		double FlowFor(double PressurePa) const;
	};

	/** The loss law of a restriction for oil at a state. Zero area gives a closed law. */
	FFlowLaw RestrictionLaw(const FRestriction& Hole, const FOilProps& Oil);

	/** Two restrictions in series (the same flow through both): the losses add. */
	FFlowLaw SeriesLaw(const FFlowLaw& L1, const FFlowLaw& L2);

	/** N identical round holes in parallel, each of diameter D and length L. The
	 *  law of N parallel holes equals one hole of N times the area with the
	 *  hydraulic diameter of one. */
	FRestriction RoundHoles(int Count, double DiameterM, double LengthM, double Cd);

	/** The gap of height H over a land of width W along a perimeter P (the curtain
	 *  under a lifted shim, the clearance round a cone): a slot. */
	FRestriction SlotGap(double PerimeterM, double GapM, double LandWidthM, double Cd);

	// ---------------------------------------------------------------------
	// Ideal gas, polytropic (air springs, the trapped air in a fork leg, nitrogen)
	// ---------------------------------------------------------------------

	/** Absolute pressure after a polytropic change V0 -> V at fixed gas mass,
	 *  p = p0 (V0/V)^n, with the charge scaled by absolute temperature (a sealed
	 *  charge's pressure at fixed volume is proportional to T). */
	inline double PolytropicPressure(double P0Abs, double V0, double V, double Index, double TempRatio)
	{
		return P0Abs * TempRatio * std::pow(V0 / V, Index);
	}
}
