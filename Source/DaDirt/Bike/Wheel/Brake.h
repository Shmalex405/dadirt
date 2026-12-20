// Brake.h — hydraulic disc brakes, front and rear, and the heat they make.
//
// Where brake torque comes from: the rider's finger (or foot) pushes a lever
// that pushes a small piston (the master cylinder) into brake fluid. Fluid
// does not compress, so the pressure p = F x (lever ratio) / A_master appears
// everywhere in the line, and pushes the caliper's much bigger pistons with
// p x A_caliper. A floating caliper squeezes the disc between two pads with
// that force N; each pad rubs with friction mu N at the pad's effective
// radius r_eff on the disc, two pads:
//
//     T = 2 mu p A_caliper r_eff,     p = F_lever x ratio / A_master
//
// On the front the lever and the hydraulics multiply a 100 N pull by about
// 64 (lever 4.5 x piston areas 14.2): 6.4 kN of pad clamp.
// Every joule of the bike's speed the brake takes ends up as heat in the
// disc (mostly) and pads; the disc is a lumped mass that heats by friction
// and cools by convection (faster with speed) and radiation. Pad friction
// falls when they get too hot (fade), and the caliper's fluid boils if it
// reaches DOT 4's boiling point, which in a real brake means the lever goes
// to the bar. docs/bike/Wheel.md section 7.

#pragma once

#include "Bike/Common/BikeCommon.h"

namespace DaBike::Wheel
{
	/** The brake disc (rotor) as built. Defaults: the reference FRONT. */
	struct FBrakeDiscSpec
	{
		/** Outer diameter, m. [manual: Y-EU / Y-US 2027, 270 mm front] */
		double OuterDiameterM = 0.270;
		/** Thickness, m. [typical, confirm: 3.0 mm new in the 2015/2016 manuals; the 2027 OSM prints only the wear limit, 2.5 mm (manual, OSM 2027 p. 2-5)] */
		double ThicknessM = 3.0e-3;
		/** Diameter of the centre hole (the disc bolts to the hub inside the band), m. [typical, confirm: measure] */
		double InnerDiameterM = 0.105;
		/** Share of the annulus that is steel after the wave cut-outs and lightening holes. [typical, confirm: weigh the disc] */
		double SolidFraction = 0.62;
		/** Martensitic stainless (AISI 410/420 class) disc steel. [catalogue: MatWeb AISI 410: 7,800 kg/m3, 460 J/(kg K), 24.9 W/(m K)] */
		double DensityKgPerM3 = 7800.0;
		double SpecificHeatJPerKgK = 460.0;
		double ConductivityWPerMK = 24.9;
		/** Emissivity of a used, oxidised disc face. [typical, confirm: oxidised steel 0.5-0.8, bright 0.1-0.3] */
		double Emissivity = 0.55;
	};

	/** Pad friction against pad-face temperature, for a sintered metal pad. */
	struct FPadFrictionPoint
	{
		double TempK = 0.0;
		double Mu = 0.0;
	};

	struct FBrakeSpec
	{
		/** Front: hand lever. Ratio = pivot-to-finger / pivot-to-pushrod. [typical, confirm: measure the lever; finger centre for
		 *  two-finger braking. The OSM gives the lever's reach from the grip, 100 mm standard (86-105), not its ratio: manual, OSM 2027 p. 3-24] */
		double LeverPivotToInputM = 0.090;
		double LeverPivotToPushrodM = 0.020;
		/** Master cylinder bore, m. [manual, OSM 2027 p. 2-5: 9.52 mm] */
		double MasterBoreM = 9.52e-3;
		/** Caliper pistons on the pushing side of a floating (sliding) caliper. [manual, OSM 2027 p. 2-5: 2 x 25.40 mm, the
		 *  YZ450F-size brake; it replaces the 2015 manual's 2 x 22.65 mm, which the reference sheet had carried as a placeholder] */
		int PistonCount = 2;
		double PistonBoreM[4] = { 25.40e-3, 25.40e-3, 0.0, 0.0 };
		/** Floating caliper: the pistons push one pad, the body pulls the other with the same force. Fixed (opposed) calipers count the pistons on one side. */
		bool bFloatingCaliper = true;

		FBrakeDiscSpec Disc;
		/** Pad: radial height of the lining and its area, m and m2. [typical, confirm: measure a YZ front pad] */
		double PadRadialHeightM = 0.032;
		double PadAreaM2 = 15.0e-4;
		/** New lining thickness, m. [typical, confirm: 2016 OSM, 4.4 mm front, 6.4 mm rear; the 2027 OSM prints only the 1.0 mm limit (manual, OSM 2027 p. 2-5)] */
		double PadLiningM = 4.4e-3;
		/** Gap between the pad's outer edge and the disc's outer edge, m. [typical, confirm] */
		double PadEdgeMarginM = 2.0e-3;
		/** Sintered copper-based friction material: rho, c, k for the heat partition. [typical, confirm: sintered Cu-based friction materials 5,000-6,000 kg/m3, 400-500 J/(kg K), 20-40 W/(m K)] */
		double PadDensityKgPerM3 = 5500.0;
		double PadSpecificHeatJPerKgK = 450.0;
		double PadConductivityWPerMK = 25.0;
		/** Pad mu against temperature. Sintered MX pads are coded "GG"/"HH" under
		 *  SAE J866 (mu 0.45-0.55 / above 0.55, cold and hot, the hot test reaching
		 *  about 340 C). The fade knee above that is [typical, confirm against a
		 *  maker's dyno curve]. Held flat beyond the ends. */
		int FrictionPointCount = 5;
		FPadFrictionPoint Friction[8] = {
			{ CelsiusToK(20.0), 0.45 },
			{ CelsiusToK(300.0), 0.47 },
			{ CelsiusToK(450.0), 0.45 },
			{ CelsiusToK(550.0), 0.38 },
			{ CelsiusToK(650.0), 0.30 } };

		/** Caliper body and the fluid in it, as one lumped node. [typical, confirm: Nissin 2-piston caliper body ~0.35 kg aluminium, 900 J/(kg K)] */
		double CaliperMassKg = 0.35;
		double CaliperSpecificHeatJPerKgK = 900.0;
		/** Conductance disc -> pads -> pistons -> caliper, W/K. [typical, confirm: pad lining and backing plate in series, small piston contact; 0.5-2 W/K] */
		double CaliperConductanceWPerK = 1.0;
		/** Caliper outside area for its own cooling, m2. [typical, confirm] */
		double CaliperAreaM2 = 0.02;
		/** DOT 4 [manual, OSM 2027 p. 2-5]: minimum boiling point dry and wet (3.7 % water). [catalogue: FMVSS 116, as tabled on Wikipedia "Brake fluid"] */
		double FluidBoilDryK = CelsiusToK(230.0);
		double FluidBoilWetK = CelsiusToK(155.0);
		bool bFluidWet = false;
	};

	FBrakeSpec FrontBrakeSpec();
	FBrakeSpec RearBrakeSpec();

	struct FBrakeDerived
	{
		FBrakeSpec Spec;
		double LeverRatio = 0.0;
		double MasterAreaM2 = 0.0;
		double CaliperAreaM2 = 0.0;           // pistons on the pushing side
		double HydraulicRatio = 0.0;          // caliper area / master area
		double EffectiveRadiusM = 0.0;        // pad centroid on the disc (uniform wear)
		double ClampPerLeverN = 0.0;          // pad clamp force per newton at the lever
		double TorquePerLeverNmPerN = 0.0;    // at mu = 1; multiply by mu
		double DiscMassKg = 0.0;
		double DiscCoolingAreaM2 = 0.0;       // both faces
		double DiscSweptAreaM2 = 0.0;         // both faces of the rubbing band
		double DiscHeatShare = 0.0;           // gamma: share of the friction heat that enters the disc
		double DiscPolarInertiaKgM2 = 0.0;
		double DiscDiametralInertiaKgM2 = 0.0;
	};

	FBrakeDerived DeriveBrake(const FBrakeSpec& Spec);

	struct FBrakeState
	{
		double DiscTempK = KStdTempK;
		double CaliperTempK = KStdTempK;     // stands for the fluid in the caliper
		double AmbientTempK = KStdTempK;
		double HeatInJ = 0.0;                // friction energy since reset (both disc and pads)
	};

	/** What the brake does to the wheel at one instant. Pure: computed from the
	 *  arguments and the state, changes nothing (README rule 8). */
	struct FBrakeTorque
	{
		double PressurePa = 0.0;
		double ClampN = 0.0;                 // pad force on the disc
		double Mu = 0.0;                     // at the present disc temperature
		double TorqueCapacityNm = 0.0;       // the most friction torque the brake holds right now
		/** Torque on the wheel if it is turning: -sign(omega) x capacity. At
		 *  omega = 0 it is 0 and the wheel solver must treat the brake as a
		 *  clutch holding up to the capacity (as ADirtWheel::ApplyBrake does). */
		double TorqueNm = 0.0;
		/** Friction power if the wheel slides past the pads: capacity x |omega|.
		 *  When the solver holds the wheel (stiction) the true power is |T omega| = 0. */
		double DissipatedPowerW = 0.0;
		double FadeRatio = 1.0;              // mu now / mu cold
	};

	/** What a Step reports about the heat. */
	struct FBrakeHeat
	{
		double ConvectionWPerM2K = 0.0;
		double DiscTempK = 0.0;
		double CaliperTempK = 0.0;
		bool bFluidBoiling = false;
	};

	/** Pad mu at a temperature (linear between the points). */
	double PadMu(const FBrakeSpec& Spec, double TempK);

	/** Forced convection from a disc on a moving motorcycle, W/(m2 K):
	 *  Limpert's solid-rotor correlations (Brake Design and Safety, ch. 3),
	 *  laminar h = 0.70 (k/D) Re^0.55, turbulent h = 0.04 (k/D) Re^0.8,
	 *  Re = rho v D / mu, taking the larger, floored by natural convection
	 *  from a vertical plate (Holman, h = 1.42 (dT/L)^1/4). */
	double DiscConvectionWPerM2K(double SpeedMs, double DiscDiameterM, double DiscTempK, double AmbientK);

	/** The brake's torque on the wheel: lever (or pedal) force in N, wheel spin
	 *  relative to the caliper in rad/s (forward positive; the multibody owns
	 *  it). Pure: safe to call at RK4's trial states. Microseconds. */
	FBrakeTorque BrakeTorque(const FBrakeDerived& Brake, const FBrakeState& State, double LeverForceN, double WheelOmegaRadS);

	/** Once per substep: heat the disc and caliper with the friction power the
	 *  substep actually dissipated (the stage-weighted average of |T omega| over
	 *  the RK4 stages, W) and cool them at road speed SpeedMs (m/s) for Dt s. */
	FBrakeHeat Step(const FBrakeDerived& Brake, FBrakeState& State, double DissipatedPowerW, double SpeedMs, double Dt);
}
