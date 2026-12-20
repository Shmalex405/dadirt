// SuspensionSprings.h — everything in a fork or shock that pushes back by position:
// the steel coil, an air spring (main + negative chamber), the air trapped above
// the oil in a fork leg, the shock's elastomer bump stop; plus seal and bushing
// friction, which every unit has.
//
// Sign convention (docs/bike/README.md): travel 0 at full extension, positive
// compressing; a force is positive pushing the ends apart.
//
// Physics and numbers: docs/bike/Suspension.md sections 1 and 7.

#pragma once

#include "Bike/Common/BikeCommon.h"

namespace DaBike::Suspension
{
	// ---------------------------------------------------------------------
	// Spring steel (Shigley's Mechanical Engineering Design, 10th ed., ch. 10)
	// ---------------------------------------------------------------------
	/** Chrome-silicon spring wire (ASTM A401), the usual suspension-spring steel:
	 *  G = 77.2 GPa (11.2 Mpsi, Table 10-5); Sut = A / d^m with A = 2005 MPa mm^m,
	 *  m = 0.108 (Table 10-4); steel density 7850 kg/m^3 (Table A-5). [handbook] */
	inline constexpr double KSpringSteelShearModulusPa = 77.2e9;
	inline constexpr double KSpringSteelYoungPa = 203.4e9;
	inline constexpr double KSpringSteelDensity = 7850.0;
	inline constexpr double KCrSiUltimateAMPa = 2005.0;
	inline constexpr double KCrSiUltimateExponent = 0.108;
	/** Allowable torsional stress at solid / full stroke, set removed, hardened and
	 *  tempered low-alloy steel: 65-75 % of Sut (Table 10-6). We check against 75 %. [handbook] */
	inline constexpr double KSpringAllowableFraction = 0.75;

	/** A helical compression spring with closed and ground ends. The manual gives the
	 *  rate and free length; the wire and coil diameters come from a catalogue (or are
	 *  typical) and the number of active coils is derived so the drawn spring has the
	 *  manual's rate: k = G d^4 / (8 D^3 n). */
	struct FCoilSpringSpec
	{
		double RateNPerM = 0.0;
		double FreeLengthM = 0.0;
		double WireDiameterM = 0.0;
		double MeanCoilDiameterM = 0.0;
		/** Closed and ground ends: one inactive coil at each end, Nt = Na + 2, solid
		 *  length = d Nt, free length = p Na + 2 d (Shigley Table 10-1). */
		double InactiveCoils = 2.0;
		double ShearModulusPa = KSpringSteelShearModulusPa;
		double DensityKgM3 = KSpringSteelDensity;
	};

	struct FCoilSpring
	{
		FCoilSpringSpec Spec;
		double ActiveCoils = 0.0;
		double TotalCoils = 0.0;
		double PitchM = 0.0;
		double SolidLengthM = 0.0;
		double BindDeflectionM = 0.0;         // free - solid
		double MassKg = 0.0;
		double EffectiveMassKg = 0.0;         // one third of the active coils' mass (Rayleigh), what moves with the end
		double SurgeHz = 0.0;                 // first standing wave, both ends fixed (Shigley eq. 10-25)
		double SpringIndex = 0.0;             // C = D / d
		double WahlFactor = 0.0;              // curvature + direct shear correction (Shigley eq. 10-5)
		double UltimateStrengthPa = 0.0;
		double AllowableShearPa = 0.0;
		/** The solid coil stack's axial stiffness (a steel tube of the wire's section),
		 *  what the spring becomes past coil bind. */
		double SolidStiffnessNPerM = 0.0;

		void Derive();
		/** Force for a deflection from free length; past coil bind the solid stack takes over. */
		double ForceAt(double DeflectionM) const;
		double ShearStressAt(double DeflectionM) const;
	};

	// ---------------------------------------------------------------------
	// Air
	// ---------------------------------------------------------------------
	/** Polytropic index for air or nitrogen compressed in a suspension stroke: between
	 *  isothermal (1.0: slow, heat flows to the walls) and adiabatic (1.4 for a diatomic
	 *  gas: fast, no time for heat to flow). A landing compresses in ~0.1 s, near the
	 *  adiabatic end, but the air above fork oil is churned with splashed oil and steel,
	 *  so we take 1.3. [typical, confirm: the forkspring bench prints 1.0 and 1.4 too] */
	inline constexpr double KSuspensionPolytropicIndex = 1.3;

	/** An air spring with a negative chamber (WP AER, KYB/Showa air forks). An air
	 *  piston on a shaft: the main chamber above it pushes the leg out, the negative
	 *  chamber below it (around the shaft) pulls the leg in. Near full extension a
	 *  balance port connects the chambers, so after setting the main pressure both
	 *  hold the same pressure at full extension. */
	struct FAirSpringSpec
	{
		double PistonDiameterM = 0.0;
		double ShaftDiameterM = 0.0;
		double MainVolumeM3 = 0.0;            // at full extension
		double NegativeVolumeM3 = 0.0;        // at full extension
		double BalancePortTravelM = 0.0;      // chambers connected below this travel
		double ChargePressurePa = 0.0;        // gauge, set at full extension, port open
		double ChargeTempK = KStdTempK + 5.0; // charged at 20 C
		double PolytropicIndex = KSuspensionPolytropicIndex;
	};

	struct FAirSpringForce
	{
		double MainPa = 0.0;                  // absolute
		double NegativePa = 0.0;              // absolute
		double ForceN = 0.0;
	};

	/** Force at a travel and gas temperature. The chambers are sealed from each other past
	 *  the balance port, so each follows its own polytrope from the port; the force is a
	 *  function of position alone (no state) while nothing leaks. */
	FAirSpringForce AirSpringForce(const FAirSpringSpec& Spec, double TravelM, double GasTempK);

	/** The air trapped above the oil in a sealed fork leg. Pushing the inner tube in
	 *  shrinks the leg's volume by its swept area times travel; the oil level sets how
	 *  much air there is to start with, so more oil = less air = a steeper rise at the
	 *  end of the stroke (the classic way to tune bottoming). */
	struct FAirGapSpec
	{
		/** Leg's internal volume at full extension, net of everything solid (cartridge,
		 *  spring, rod, adjusters) and of the cartridge's own sealed oil. */
		double SealedFreeVolumeM3 = 0.0;
		double OilVolumeM3 = 0.0;             // the outer chamber's oil, measured cold
		double SweptDiameterM = 0.0;          // the inner tube's outside diameter
		double FillTempK = KStdTempK + 5.0;   // filled and sealed at 20 C, at atmospheric pressure
		double OilExpansionPerK = 7.0e-4;     // the oil swells as it warms and takes air volume
		double PolytropicIndex = KSuspensionPolytropicIndex;
	};

	struct FAirGapForce
	{
		double AirVolumeM3 = 0.0;
		double PressurePa = 0.0;              // absolute
		double ForceN = 0.0;
		bool bHydraulicLock = false;          // the oil filled the leg
	};

	/** Air volume at full extension for a fill, then the force at a travel and temperature. */
	double AirGapVolumeAtTopOut(const FAirGapSpec& Spec, double OilTempK);
	FAirGapForce AirGapForce(const FAirGapSpec& Spec, double TravelM, double OilTempK);

	// ---------------------------------------------------------------------
	// Elastomer bump stop (the shock's bottoming bumper)
	// ---------------------------------------------------------------------
	/** Young's modulus of a rubber from its Shore A hardness (Gent 1958, "On the relation
	 *  between indentation hardness and Young's modulus", IRI Trans. 34):
	 *  E [MPa] = 0.0981 (56 + 7.62336 S) / (0.137505 (254 - 2.54 S)). [handbook] */
	double ShoreAToYoungPa(double ShoreA);

	/** A hollow elastomer cylinder squeezed along its axis. Its ends slip on the steel,
	 *  so it bulges freely: uniaxial compression of an incompressible neo-Hookean solid,
	 *  nominal stress = (E/3) (1/lambda^2 - lambda), lambda = compressed / free length
	 *  (Treloar, The Physics of Rubber Elasticity, 3rd ed., ch. 5). */
	struct FBumperSpec
	{
		double OuterDiameterM = 0.0;
		double InnerDiameterM = 0.0;
		double FreeLengthM = 0.0;
		double ShoreA = 0.0;
		double ContactTravelM = 0.0;          // unit travel at which it first touches
	};

	struct FBumper
	{
		FBumperSpec Spec;
		double YoungPa = 0.0;
		double AreaM2 = 0.0;
		void Derive();
		/** Force at a unit travel (0 before contact). */
		double ForceAt(double TravelM) const;
	};

	// ---------------------------------------------------------------------
	// Friction: seals and bushings
	// ---------------------------------------------------------------------
	/** Seal drag (breakaway and sliding, joined by a Stribeck curve) plus bushing
	 *  friction mu x (sum of the bushing normal loads), which a fork gets when the
	 *  axle is pushed sideways (braking, landing on the front). */
	struct FFrictionSpec
	{
		double SealBreakawayN = 0.0;
		double SealSlidingN = 0.0;
		/** Speed over which breakaway falls to sliding (the Stribeck velocity): of the order
		 *  of mm/s for elastomer seals on hard chrome. [typical, confirm] */
		double StribeckVelocityMs = 5.0e-3;
		double BushingFrictionCoeff = 0.0;
		/** Numerical, not physical: below this speed friction is treated as a steep
		 *  viscous slope so an explicit integrator does not chatter. The multibody's step
		 *  sets it; keep it well under the Stribeck velocity. */
		double RegularisationVelocityMs = 0.5e-3;
	};

	/** Signed friction force (positive when compressing: it resists the motion). */
	double FrictionForce(const FFrictionSpec& Spec, double VelocityMs, double BushingNormalSumN);
}
