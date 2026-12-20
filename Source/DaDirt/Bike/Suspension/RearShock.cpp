// RearShock.cpp — the reference KYB shock valving, the unit's forces and heat.
// See RearShock.h and docs/bike/Suspension.md section 8.

#include "Bike/Suspension/RearShock.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension
{
	// -----------------------------------------------------------------------
	// Reference valving. No stock KYB stack is published. The shapes follow the
	// only complete published motocross 50 mm stack, Schickhofer et al. 2023
	// (arXiv 2312.17175, Table 1: compression 19 shims, radii 12-22.5 mm, clamp
	// radius 11 mm, a 16 mm x 0.10 crossover; rebound 13 shims, radii 12-20 mm,
	// clamp radius 11.5 mm), resized to the 44 mm compression / 40 mm rebound
	// faces tuners report for the KYB YZ shock. The counts are chosen so the
	// dyno lands in Restackor's zones. All [typical, confirm] unless marked.
	// -----------------------------------------------------------------------

	FValveSpec ReferenceShockPiston()
	{
		FValveSpec V;
		V.Name = "shock main piston (50 mm)";
		// Compression: oil from below the piston to the shaft side, opening the stack on top.
		V.Compression.bStack = true;
		V.Compression.StackPath.Ports = RoundHoles(4, 8.0 * KMmToM, 12.0 * KMmToM, KPortCdCompression);  // [typical, confirm]
		{
			FShimStackSpec& S = V.Compression.StackPath.Stack;
			S.ClampDiameterM = 22.0 * KMmToM;             // [paper] Schickhofer: clamp radius 11 mm
			S.SeatDiameterM = 42.0 * KMmToM;              // [typical, confirm]
			S.PortInnerDiameterM = 30.0 * KMmToM;         // [typical, confirm]
			S.WindowFraction = 0.6;                       // [typical, confirm]
			S.SeatLandWidthM = 1.0 * KMmToM;              // [typical, confirm]
			S.Shims = {                                   // face first. [typical, confirm] after Schickhofer's compression stack
				{ 44.0e-3, 0.15e-3 }, { 44.0e-3, 0.10e-3 },
				{ 32.0e-3, 0.15e-3 },                     // crossover (Schickhofer: 16 mm radius x 0.10)
				{ 44.0e-3, 0.20e-3 }, { 44.0e-3, 0.20e-3 }, { 42.0e-3, 0.20e-3 }, { 40.0e-3, 0.20e-3 },
				{ 38.0e-3, 0.20e-3 }, { 36.0e-3, 0.20e-3 }, { 32.0e-3, 0.20e-3 }, { 28.0e-3, 0.25e-3 },
				{ 24.0e-3, 0.25e-3 },
			};
		}
		V.Compression.StackPath.CurtainCd = KValveCdCompression;
		// Rebound: shaft-side oil back down through the rebound ports, opening the stack below.
		V.Rebound.bStack = true;
		V.Rebound.StackPath.Ports = RoundHoles(4, 7.0 * KMmToM, 12.0 * KMmToM, KPortCdRebound);          // [typical, confirm]
		{
			FShimStackSpec& S = V.Rebound.StackPath.Stack;
			S.ClampDiameterM = 23.0 * KMmToM;             // [paper] Schickhofer: clamp radius 11.5 mm
			S.SeatDiameterM = 38.0 * KMmToM;              // [typical, confirm]
			S.PortInnerDiameterM = 28.0 * KMmToM;         // [typical, confirm]
			S.WindowFraction = 0.55;                      // [typical, confirm]
			S.SeatLandWidthM = 0.8 * KMmToM;              // [typical, confirm]
			S.Shims = {                                   // face first. [typical, confirm] after Schickhofer's rebound stack
				{ 40.0e-3, 0.15e-3 }, { 40.0e-3, 0.15e-3 }, { 40.0e-3, 0.15e-3 }, { 40.0e-3, 0.15e-3 },
				{ 28.0e-3, 0.10e-3 },                     // crossover (Schickhofer: 12 and 14 mm radius x 0.10)
				{ 38.0e-3, 0.20e-3 }, { 36.0e-3, 0.20e-3 }, { 34.0e-3, 0.20e-3 }, { 32.0e-3, 0.20e-3 },
				{ 30.0e-3, 0.20e-3 }, { 28.0e-3, 0.20e-3 },
			};
		}
		V.Rebound.StackPath.CurtainCd = KValveCdRebound;
		// The rebound clicker: a needle in the hollow shaft, bypassing the piston both ways.
		V.bNeedle = true;
		V.Needle.JetDiameterM = 3.0 * KMmToM;             // [typical, confirm]
		V.Needle.HalfAngleRad = 8.0 * KDegToRad;          // [typical, confirm]
		V.Needle.ThreadPitchM = 0.5 * KMmToM;             // [typical, confirm]
		V.Needle.ClicksPerTurn = 4;                       // [typical, confirm]
		V.Needle.MaxClicks = 30;                          // [manual, OSM 2027 p.2-6, 3-32] rebound: 30 clicks
		V.Needle.StandardClicks = 13;                     // [manual, OSM 2027 p.2-6, 3-32] 13 out standard
		V.Needle.LandLengthM = 1.0 * KMmToM;              // [typical, confirm]
		return V;
	}

	FValveSpec ReferenceShockBaseValve()
	{
		FValveSpec V;
		V.Name = "shock reservoir base valve (LSC needle, HSC poppet)";
		V.Compression.bStack = true;
		V.Compression.StackPath.Ports = RoundHoles(3, 5.0 * KMmToM, 8.0 * KMmToM, KPortCdCompression);   // [typical, confirm]
		{
			FShimStackSpec& S = V.Compression.StackPath.Stack;
			S.ClampDiameterM = 12.0 * KMmToM;             // [typical, confirm]
			S.SeatDiameterM = 24.0 * KMmToM;              // [typical, confirm]
			S.PortInnerDiameterM = 16.0 * KMmToM;         // [typical, confirm]
			S.WindowFraction = 0.5;                       // [typical, confirm]
			S.SeatLandWidthM = 0.8 * KMmToM;              // [typical, confirm]
			S.SeatOffsetM = 0.02 * KMmToM;                // light preload: the LSC needle meters the lowest speeds [typical, confirm]
			S.Shims = {                                   // [typical, confirm]
				{ 26.0e-3, 0.20e-3 }, { 26.0e-3, 0.20e-3 }, { 26.0e-3, 0.20e-3 },
				{ 24.0e-3, 0.20e-3 }, { 22.0e-3, 0.20e-3 }, { 20.0e-3, 0.20e-3 }, { 18.0e-3, 0.20e-3 }, { 16.0e-3, 0.20e-3 },
			};
		}
		V.Compression.StackPath.CurtainCd = KValveCdCompression;
		// High-speed compression: a poppet held by a spring whose preload the adjuster sets.
		V.Compression.bPoppet = true;
		{
			FPoppetSpec& P = V.Compression.Poppet;
			P.Passage = RoundHoles(3, 5.0 * KMmToM, 8.0 * KMmToM, KPortCdCompression);   // [typical, confirm]
			P.SeatDiameterM = 14.0 * KMmToM;              // [typical, confirm]
			P.PressureDiameterM = 12.0 * KMmToM;          // [typical, confirm]
			P.SpringPreloadN = 100.0;                     // with the adjuster fully out [typical, confirm]
			P.SpringRateNPerM = 80.0e3;                   // [typical, confirm]
			P.MaxLiftM = 1.5 * KMmToM;                    // [typical, confirm]
			P.LandWidthM = 0.8 * KMmToM;                  // [typical, confirm]
			P.Cd = KValveCdCompression;
			P.bAdjustable = true;
			P.AdjusterPitchM = 1.0 * KMmToM;              // [typical, confirm]
			P.AdjusterMaxTurns = 2.0;                     // [manual, OSM 2027 p.2-7, 3-33] high-speed compression: 2 turns
			P.AdjusterStandardTurns = 1.625;              // [manual, OSM 2027 p.2-7, 3-33] 1 5/8 turns out standard
		}
		// Rebound: the shaft's volume returns from the reservoir through a light check.
		V.Rebound.bPoppet = true;
		{
			FPoppetSpec& P = V.Rebound.Poppet;
			P.Passage = RoundHoles(4, 5.0 * KMmToM, 8.0 * KMmToM, KPortCdRebound);       // [typical, confirm]
			P.SeatDiameterM = 24.0 * KMmToM;              // [typical, confirm]
			P.PressureDiameterM = 22.0 * KMmToM;          // [typical, confirm]
			P.SpringPreloadN = 3.0;                       // [typical, confirm]
			P.SpringRateNPerM = 5.0e3;                    // [typical, confirm]
			P.MaxLiftM = 1.5 * KMmToM;                    // [typical, confirm]
			P.LandWidthM = 0.6 * KMmToM;                  // [typical, confirm]
			P.Cd = KValveCdRebound;
		}
		// Low-speed compression: the needle (the hand knob on the 2027), bypassing the base both ways.
		V.bNeedle = true;
		V.Needle.JetDiameterM = 1.2 * KMmToM;             // [typical, confirm]
		V.Needle.HalfAngleRad = 6.0 * KDegToRad;          // [typical, confirm]
		V.Needle.ThreadPitchM = 0.75 * KMmToM;            // [typical, confirm]
		V.Needle.ClicksPerTurn = 4;                       // [typical, confirm]
		V.Needle.MaxClicks = 20;                          // [manual, OSM 2027 p.2-7, 3-33] low-speed compression: 20 clicks
		V.Needle.StandardClicks = 8;                      // [manual, OSM 2027 p.2-7, 3-33] 8 out standard
		V.Needle.LandLengthM = 1.0 * KMmToM;              // [typical, confirm]
		return V;
	}

	FDamperSpec ReferenceShockDamper()
	{
		FDamperSpec D;
		D.Name = "KYB YZ shock damper";
		D.BoreM = 50.0 * KMmToM;                          // [catalogue] Teknik: 50 mm ID body (KYB YZ250F 2025)
		D.RodDiameterM = 16.0 * KMmToM;                   // [catalogue] Teknik: 16 mm shaft stock (the 18 mm "SX" shaft is an upgrade part)
		D.Piston = ReferenceShockPiston();
		D.Base = ReferenceShockBaseValve();
		return D;
	}

	// -----------------------------------------------------------------------
	// The unit
	// -----------------------------------------------------------------------

	void FRearShock::Derive()
	{
		Spring.Spec = Spec.Spring;
		Spring.Derive();
		Damper.Spec = Spec.Damper;
		Damper.Derive();                                   // clickers at the manual's standard (the needle and poppet specs)
		Bumper.Spec = Spec.Bumper;
		Bumper.Derive();
		// Past the stroke: the shaft's steel in compression over the body length.
		HardStopStiffnessNPerM = KSpringSteelYoungPa * Damper.RodAreaM2 / (Spec.EyeToEyeM - Spec.StrokeM);
		const FOilProps Warm = Damper.Oil.PropsAt(KStdTempK + 5.0);
		ThermalCapacityJPerK = ThermalCapacity(Spec.Thermal, Warm.DensityKgM3, Damper.Oil.Spec.SpecificHeatJPerKgK);
	}

	void FRearShock::SetClickers(double ReboundClicksOut, double LowSpeedCompressionClicksOut, double HighSpeedCompressionTurnsOut)
	{
		Damper.SetClickers(ReboundClicksOut, LowSpeedCompressionClicksOut, HighSpeedCompressionTurnsOut);
	}

	double FRearShock::GasPressurePa(double StrokeM, double TempK) const
	{
		const double V = Spec.GasVolumeM3 - Damper.RodAreaM2 * Clamp(StrokeM, 0.0, Spec.StrokeM);
		return PolytropicPressure(Spec.GasChargePa + KAtmPa, Spec.GasVolumeM3, V, Spec.GasPolytropicIndex, TempK / Spec.GasChargeTempK);
	}

	FRearShockForce FRearShock::Force(const FRearShockState& State, double StrokeM, double StrokeSpeedMs) const
	{
		FRearShockForce F;
		const double T = State.OilTempK;
		const double Deflection = Spec.SpringPreloadM + StrokeM;
		F.SpringN = Spring.ForceAt(Deflection);
		F.bCoilBind = Deflection > Spring.BindDeflectionM;
		F.GasPressurePa = GasPressurePa(StrokeM, T);
		const FDamperForce D = Damper.Force(StrokeSpeedMs, T, F.GasPressurePa, KAtmPa);
		F.GasN = D.ReservoirN;
		F.DampingN = D.DampingN;
		F.bCavitating = D.bCavitating;
		F.GasReleaseMarginPa = D.GasReleaseMarginPa;
		F.BumperN = Bumper.ForceAt(StrokeM);
		F.FrictionN = FrictionForce(Spec.Friction, StrokeSpeedMs, 0.0);
		if (StrokeM < 0.0)
		{
			F.HardStopN = HardStopStiffnessNPerM * StrokeM;
		}
		else if (StrokeM > Spec.StrokeM)
		{
			F.HardStopN = HardStopStiffnessNPerM * (StrokeM - Spec.StrokeM);
		}
		F.TotalN = F.SpringN + F.GasN + F.DampingN + F.BumperN + F.FrictionN + F.HardStopN;
		F.DampingPowerW = D.PowerW + std::max(0.0, F.FrictionN * StrokeSpeedMs);
		return F;
	}

	void FRearShock::Step(FRearShockState& State, double DissipatedPowerW, double AmbientK, double RoadSpeedMs, double Dt) const
	{
		State.OilTempK = ThermalStep(Spec.Thermal, ThermalCapacityJPerK, State.OilTempK, DissipatedPowerW, AmbientK, RoadSpeedMs, Dt);
	}
}
