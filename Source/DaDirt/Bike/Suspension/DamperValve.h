// DamperValve.h — a damper valve assembly: what decides the pressure it takes to
// push a given flow of oil through one piston (or base valve).
//
// For each direction of flow a valve has, in parallel:
//   - a stack path: the ports through the piston, in series with the curtain
//     under the shim stack (ShimStack.h), whose lift grows with the pressure;
//   - a poppet path: a spring-held plate or poppet (a check valve, the leaf-spring
//     float of a KYB mid valve, the high-speed blow-off of a KYB shock), with its
//     own passage;
// and, in both directions, a bleed: a fixed hole plus the clicker's needle jet.
// The pressure for a flow is found by solving  bleed + stack + poppet = flow.
//
// The clicker: a tapered needle in a jet. Each click backs the needle out by
// pitch / clicks-per-turn, opening an annular gap pi d z sin(alpha) round the
// needle tip. More clicks out = more bleed area = less low-speed damping.
//
// Physics and numbers: docs/bike/Suspension.md section 5.

#pragma once

#include "Bike/Common/BikeCommon.h"
#include "Bike/Suspension/ShimStack.h"
#include "Bike/Suspension/SuspensionOil.h"

namespace DaBike::Suspension
{
	/** A clicker: a tapered needle backed out of a jet. Clicks are counted out from
	 *  fully in (closed), the way the manual counts them. */
	struct FNeedleSpec
	{
		double JetDiameterM = 0.0;            // the hole the needle closes
		double HalfAngleRad = 0.0;            // needle taper, half-angle
		double ThreadPitchM = 0.0;            // adjuster thread
		int ClicksPerTurn = 0;                // detents per turn
		int MaxClicks = 0;                    // softest
		int StandardClicks = 0;               // the manual's setting
		double LandLengthM = 0.0;             // seat land along the flow
		double Cd = KBleedCd;

		/** Needle travel from closed. */
		double TravelAt(double ClicksOut) const { return ClicksOut * ThreadPitchM / ClicksPerTurn; }
		/** Annular area between a cone retracted by z and a sharp seat of diameter d:
		 *  pi z sin(a) (d - z sin(a) cos(a)), capped at the jet's own area (Merritt 1967, 3.5). */
		double AreaAt(double ClicksOut) const;
		FRestriction RestrictionAt(double ClicksOut) const;
	};

	/** A spring-held plate or poppet over a passage. Opens when the pressure on its
	 *  face beats the spring preload; lift then grows at the spring's rate. */
	struct FPoppetSpec
	{
		FRestriction Passage;                 // the ports feeding it (in series)
		double SeatDiameterM = 0.0;           // the curtain perimeter is pi x this
		double PressureDiameterM = 0.0;       // the pressure acts on this disc
		double SpringPreloadN = 0.0;
		double SpringRateNPerM = 0.0;
		double MaxLiftM = 0.0;                // the stop
		double LandWidthM = 0.0;
		double Cd = KValveCdCompression;
		/** An external adjuster that preloads the spring further (the KYB shock's high-
		 *  speed compression screw): preload += rate x (MaxTurns - TurnsOut) x pitch. */
		bool bAdjustable = false;
		double AdjusterPitchM = 0.0;
		double AdjusterMaxTurns = 0.0;
		double AdjusterStandardTurns = 0.0;

		double PreloadAt(double TurnsOut) const;
		double LiftAt(double PressurePa, double TurnsOut) const;
	};

	struct FStackPathSpec
	{
		FRestriction Ports;                   // through the piston, in series with the curtain
		FShimStackSpec Stack;
		double CurtainCd = KValveCdCompression;
	};

	struct FValveDirectionSpec
	{
		bool bStack = false;
		FStackPathSpec StackPath;
		bool bPoppet = false;
		FPoppetSpec Poppet;
	};

	struct FValveSpec
	{
		const char* Name = "";
		FValveDirectionSpec Compression;      // flow in the compression stroke
		FValveDirectionSpec Rebound;
		FRestriction FixedBleed;              // both directions: a hole in the piston, a notched face shim
		bool bNeedle = false;                 // the clicker's needle jet, both directions
		FNeedleSpec Needle;
	};

	/** What happened inside the valve at one flow (the bench prints it). */
	struct FValveFlow
	{
		double PressurePa = 0.0;
		double BleedFlowM3s = 0.0;
		double StackFlowM3s = 0.0;
		double PoppetFlowM3s = 0.0;
		double StackLiftM = 0.0;
		double PoppetLiftM = 0.0;
		double StackPressurePa = 0.0;         // across the shims (what lifts them)
		bool bLocked = false;                 // no path could pass the flow
	};

	struct FValve
	{
		FValveSpec Spec;
		FShimStack CompressionStack;
		FShimStack ReboundStack;
		double ClicksOut = 0.0;
		double PoppetTurnsOut = 0.0;

		/** Builds the stacks' lift tables; clickers to the manual's standard. */
		void Derive();
		/** Pressure drop for a flow (>= 0) in one direction: the full equilibrium solve. */
		FValveFlow Solve(bool bCompression, double FlowM3s, const FOilProps& Oil) const;
	};
}
