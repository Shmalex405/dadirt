// ShimStack.h — a shim stack: thin steel discs clamped at the centre over a
// piston's ports, bent open by the oil pressure under them.
//
// Each shim is a thin annular plate (Kirchhoff plate theory): clamped at the
// clamp radius, free at its outer edge. Shims of the same diameter lying on each
// other bend as one plate whose stiffness is the sum of theirs (D ~ E t^3, so two
// 0.1 mm shims are a quarter as stiff as one 0.2 mm shim). Shims of different
// diameters touch at the outer edge of the smaller one (the leaf-spring result),
// so a tapered stack is a chain of plates pushing on each other at rings, and a
// small "crossover" shim leaves a gap that closes at a certain lift: two-stage
// damping. The face shim sits on the outer seat of the ports; a dished seat
// (preload) bends the stack back at rest so nothing flows until the pressure
// overcomes it, a negative offset (float) leaves a gap open at rest.
//
// Derive() solves the contact problem at a ladder of pressures and tabulates the
// lift of the face shim off its seat, which is all the flow model needs. The
// physics and the checks: docs/bike/Suspension.md section 4.

#pragma once

#include "Bike/Common/BikeCommon.h"

#include <vector>

namespace DaBike::Suspension
{
	/** Shim steel (hardened carbon spring steel): E = 210 GPa, nu = 0.305, the values
	 *  Schickhofer et al. 2023 (arXiv 2312.17175, Table 1) use for motocross damper
	 *  shims; Shigley (10th ed., Table A-5) gives 207 GPa and 0.292 for carbon steel. [handbook] */
	inline constexpr double KShimYoungPa = 210.0e9;
	inline constexpr double KShimPoisson = 0.305;

	struct FShim
	{
		double DiameterM = 0.0;
		double ThicknessM = 0.0;
	};

	struct FShimStackSpec
	{
		/** From the piston face (first: the face shim on the seat) to the clamp (last). */
		std::vector<FShim> Shims;
		double ClampDiameterM = 0.0;          // the clamp washer: everything inside this radius is held rigid
		double SeatDiameterM = 0.0;           // outer sealing land the face shim lifts off
		double PortInnerDiameterM = 0.0;      // inner edge of the port windows: pressure acts from here to the seat
		double WindowFraction = 1.0;          // share of the circumference that is open port window
		double SeatLandWidthM = 0.0;          // radial width of the outer seat (the length of the curtain gap)
		/** + preload: the seat stands proud of the clamp face, so the stack is bent back at
		 *  rest and nothing flows until the pressure overcomes it; - float: a gap open at rest. */
		double SeatOffsetM = 0.0;
		double YoungPa = KShimYoungPa;
		double Poisson = KShimPoisson;
	};

	/** The contact solution at one pressure. */
	struct FShimStackSolution
	{
		double PressurePa = 0.0;
		double LiftM = 0.0;                   // face shim off its seat
		double SeatForceN = 0.0;              // what the seat still pushes back with (0 once open)
		double MaxClampStressPa = 0.0;        // bending stress at the clamp, the most loaded shim
		int ActiveContacts = 0;               // rings where shims press on each other
	};

	/** A group of consecutive shims of one diameter: they bend as one plate. */
	struct FShimGroup
	{
		double OuterRadiusM = 0.0;
		double FlexRigidityNm = 0.0;          // sum of E t^3 / (12 (1 - nu^2))
		double ThicknessM = 0.0;              // total
		double ThickestM = 0.0;               // for the stress check
	};

	/** Where two groups can press on each other: at the outer edge of the smaller one. */
	struct FShimContact
	{
		int Front = 0;                        // nearer the piston face
		int Back = 0;
		double RadiusM = 0.0;
		double InitialGapM = 0.0;             // thickness of the smaller shims between them
	};

	struct FShimStack
	{
		FShimStackSpec Spec;

		// --- derived ---
		std::vector<FShimGroup> Groups;
		std::vector<FShimContact> Contacts;
		/** Constraint gaps g = Q0 + p QP + M z (contacts first, the seat last), z the ring
		 *  forces. Built from the plate responses at derive time. */
		std::vector<double> Q0, QP, M;
		/** Clamp curvature of each group: Kappa0 + p KappaP + KappaZ z. */
		std::vector<double> Kappa0, KappaP, KappaZ;
		int NumConstraints = 0;

		std::vector<double> TablePressurePa;  // quadratic ladder 0..TableMaxPressurePa
		std::vector<double> TableLiftM;
		std::vector<double> TableStressPa;
		double TableMaxPressurePa = 0.0;
		double CrackPressurePa = 0.0;         // the face first lifts (0 for a floating stack)
		double InitialStiffnessPaPerM = 0.0;  // dp/dlift just after cracking
		bool bValid = false;

		void Derive();
		/** Full contact solve at one pressure (what the table is built from). */
		FShimStackSolution Solve(double PressurePa) const;
		/** Lift from the table (linear beyond its end: linear plate theory). */
		double LiftAt(double PressurePa) const;
		double ClampStressAt(double PressurePa) const;
	};

	/** Deflection of one annular plate, inner edge clamped at B, outer edge free at A,
	 *  under a ring load (total force F at radius R) or a uniform pressure band
	 *  [R1, R2]. Exposed for the bench, which checks it against the closed form. */
	struct FPlateLoad
	{
		bool bRing = true;
		double R1 = 0.0;                      // ring radius, or band inner radius
		double R2 = 0.0;                      // band outer radius
		double Magnitude = 0.0;               // ring: total force N; band: pressure Pa
	};
	void AnnularPlateResponse(double ClampR, double OuterR, double FlexRigidity, double Poisson,
		const FPlateLoad& Load, const std::vector<double>& QueryR, std::vector<double>& OutW, double& OutClampCurvature);
}
