// ForkLeg.cpp — the reference KYB 48 SSS valving, the leg's forces, heat, benches.
// See ForkLeg.h and docs/bike/Suspension.md section 7.

#include "Bike/Suspension/ForkLeg.h"

#include <algorithm>
#include <cmath>

namespace DaBike::Suspension
{
	// -----------------------------------------------------------------------
	// Reference valving. No stock KYB SSS stack is published (Suspension.md 5.6);
	// the shapes follow what tuners report for the 2018+ 25 mm cartridge (base
	// face shims 32 mm tapering to a 15-16 mm clamp; mid-valve rebound face
	// 21 x 0.11 tapering to a 12 mm clamp; a leaf-spring mid-valve check), and the
	// counts and thicknesses are chosen so the dyno lands in Restackor's zones.
	// All [typical, confirm].
	// -----------------------------------------------------------------------

	FValveSpec ReferenceForkMidValve()
	{
		FValveSpec V;
		V.Name = "fork mid valve (25 mm piston on a 12.5 mm rod)";
		// Rebound: the stack under the mid-valve piston.
		V.Rebound.bStack = true;
		V.Rebound.StackPath.Ports = RoundHoles(3, 4.0 * KMmToM, 8.0 * KMmToM, KPortCdRebound);   // [typical, confirm]
		FShimStackSpec& S = V.Rebound.StackPath.Stack;
		S.ClampDiameterM = 10.0 * KMmToM;                 // [typical, confirm] (forum lead: a 12 x 0.25 shim at the back of the stack)
		S.SeatDiameterM = 20.0 * KMmToM;                  // [typical, confirm]
		S.PortInnerDiameterM = 14.0 * KMmToM;             // [typical, confirm]
		S.WindowFraction = 0.55;                          // [typical, confirm]
		S.SeatLandWidthM = 0.6 * KMmToM;                  // [typical, confirm]
		S.Shims = {                                       // [typical, confirm] face 21 x 0.11 (forum lead), taper to the clamp
			{ 21.0e-3, 0.10e-3 }, { 21.0e-3, 0.10e-3 }, { 21.0e-3, 0.10e-3 },
			{ 14.0e-3, 0.10e-3 },                         // crossover: the face bends freely until this gap closes
			{ 20.0e-3, 0.10e-3 }, { 20.0e-3, 0.10e-3 }, { 20.0e-3, 0.10e-3 }, { 20.0e-3, 0.10e-3 }, { 20.0e-3, 0.10e-3 },
			{ 18.0e-3, 0.10e-3 }, { 18.0e-3, 0.10e-3 }, { 16.0e-3, 0.10e-3 }, { 14.0e-3, 0.10e-3 },
		};
		V.Rebound.StackPath.CurtainCd = KValveCdRebound;
		// Compression: a check plate on a leaf spring (KYB since the 2018 YZ450F, Dirt Rider).
		V.Compression.bPoppet = true;
		FPoppetSpec& P = V.Compression.Poppet;
		P.Passage = RoundHoles(4, 4.5 * KMmToM, 8.0 * KMmToM, KPortCdCompression);          // [typical, confirm]
		P.SeatDiameterM = 20.0 * KMmToM;                  // [typical, confirm]
		P.PressureDiameterM = 18.0 * KMmToM;              // [typical, confirm]
		P.SpringPreloadN = 20.0;                          // [typical, confirm]
		P.SpringRateNPerM = 60.0e3;                       // [typical, confirm]
		P.MaxLiftM = 1.0 * KMmToM;                        // [typical, confirm]
		P.LandWidthM = 0.6 * KMmToM;                      // [typical, confirm]
		P.Cd = KValveCdCompression;
		// The rebound clicker: a needle in the hollow damper rod bypassing the piston both ways.
		V.bNeedle = true;
		V.Needle.JetDiameterM = 2.8 * KMmToM;             // [typical, confirm]
		V.Needle.HalfAngleRad = 12.0 * KDegToRad;         // [typical, confirm]
		V.Needle.ThreadPitchM = 0.5 * KMmToM;             // [typical, confirm]
		V.Needle.ClicksPerTurn = 4;                       // [typical, confirm]
		V.Needle.MaxClicks = 20;                          // [manual, OSM 2027 p.2-6, 3-30] rebound: 20 clicks out softest, 0 hardest
		V.Needle.StandardClicks = 12;                     // [manual, OSM 2027 p.2-6, 3-30] 12 out standard
		V.Needle.LandLengthM = 1.0 * KMmToM;              // [typical, confirm]
		return V;
	}

	FValveSpec ReferenceForkBaseValve()
	{
		FValveSpec V;
		V.Name = "fork base valve (compression)";
		V.Compression.bStack = true;
		V.Compression.StackPath.Ports = RoundHoles(3, 5.0 * KMmToM, 10.0 * KMmToM, KPortCdCompression); // [typical, confirm]
		FShimStackSpec& S = V.Compression.StackPath.Stack;
		S.ClampDiameterM = 15.0 * KMmToM;                 // [typical, confirm] forum lead: "tapering to 15 clamp shims"
		S.SeatDiameterM = 30.0 * KMmToM;                  // [typical, confirm]
		S.PortInnerDiameterM = 21.0 * KMmToM;             // [typical, confirm]
		S.WindowFraction = 0.55;                          // [typical, confirm]
		S.SeatLandWidthM = 0.8 * KMmToM;                  // [typical, confirm]
		S.Shims = {                                       // [typical, confirm] face 32 mm (forum lead), taper 28/24/20/16
			{ 32.0e-3, 0.15e-3 }, { 32.0e-3, 0.15e-3 }, { 32.0e-3, 0.15e-3 }, { 32.0e-3, 0.15e-3 },
			{ 32.0e-3, 0.15e-3 }, { 32.0e-3, 0.15e-3 },
			{ 30.0e-3, 0.20e-3 }, { 28.0e-3, 0.20e-3 }, { 26.0e-3, 0.20e-3 }, { 24.0e-3, 0.20e-3 },
			{ 22.0e-3, 0.20e-3 }, { 20.0e-3, 0.20e-3 }, { 18.0e-3, 0.20e-3 },
		};
		V.Compression.StackPath.CurtainCd = KValveCdCompression;
		// Rebound: the rod's volume returns from the compensator through a light check.
		V.Rebound.bPoppet = true;
		FPoppetSpec& P = V.Rebound.Poppet;
		P.Passage = RoundHoles(4, 4.0 * KMmToM, 10.0 * KMmToM, KPortCdRebound);             // [typical, confirm]
		P.SeatDiameterM = 24.0 * KMmToM;                  // [typical, confirm]
		P.PressureDiameterM = 22.0 * KMmToM;              // [typical, confirm]
		P.SpringPreloadN = 3.0;                           // [typical, confirm]
		P.SpringRateNPerM = 5.0e3;                        // [typical, confirm]
		P.MaxLiftM = 1.0 * KMmToM;                        // [typical, confirm]
		P.LandWidthM = 0.6 * KMmToM;                      // [typical, confirm]
		P.Cd = KValveCdRebound;
		// The compression clicker: a needle bypassing the base valve both ways.
		V.bNeedle = true;
		V.Needle.JetDiameterM = 2.0 * KMmToM;             // [typical, confirm]
		V.Needle.HalfAngleRad = 12.0 * KDegToRad;         // [typical, confirm]
		V.Needle.ThreadPitchM = 0.5 * KMmToM;             // [typical, confirm]
		V.Needle.ClicksPerTurn = 4;                       // [typical, confirm]
		V.Needle.MaxClicks = 20;                          // [manual, OSM 2027 p.2-6, 3-30] compression: 20 clicks
		V.Needle.StandardClicks = 12;                     // [manual, OSM 2027 p.2-6, 3-30] 12 out standard
		V.Needle.LandLengthM = 1.0 * KMmToM;              // [typical, confirm]
		return V;
	}

	FDamperSpec ReferenceForkDamper()
	{
		FDamperSpec D;
		D.Name = "KYB 48 SSS cartridge";
		D.BoreM = 25.0 * KMmToM;                          // [catalogue] Dirt Rider 2018 YZ450F: cylinder and piston 24 -> 25 mm; YZ250F from 2019
		D.RodDiameterM = 12.5 * KMmToM;                   // [typical, confirm] 12.5 mm on the 24 mm cartridge (Vital MX); assumed kept
		D.Piston = ReferenceForkMidValve();
		D.Base = ReferenceForkBaseValve();
		return D;
	}

	// -----------------------------------------------------------------------
	// The leg
	// -----------------------------------------------------------------------

	void FForkLeg::Derive()
	{
		Spring.Spec = Spec.Spring;
		Spring.Derive();
		Damper.Spec = Spec.Damper;
		Damper.Derive();
		CompensatorAreaM2 = 0.25 * KPi * Square(Spec.CompensatorDiameterM);
		OilLockCupAreaM2 = 0.25 * KPi * Square(Spec.OilLockCupDiameterM);
		const double Od = Spec.InnerTubeOuterDiameterM;
		const double Id = Od - 2.0 * Spec.InnerTubeWallM;
		HardStopStiffnessNPerM = KSpringSteelYoungPa * 0.25 * KPi * (Od * Od - Id * Id) / Spec.InnerTubeLengthM;
		const FOilProps Warm = Damper.Oil.PropsAt(KStdTempK + 5.0);
		ThermalCapacityJPerK = ThermalCapacity(Spec.Thermal, Warm.DensityKgM3, Damper.Oil.Spec.SpecificHeatJPerKgK);
	}

	void FForkLeg::SetClickers(double CompressionClicksOut, double ReboundClicksOut)
	{
		Damper.SetClickers(ReboundClicksOut, CompressionClicksOut, 0.0);
	}

	double FForkLeg::CompensatorPressurePa(double TravelM, double OilTempK, double AirPa) const
	{
		// The rod entering and the oil swelling both push the compensator piston back.
		const double Displaced = Damper.RodAreaM2 * std::max(0.0, TravelM)
			+ Spec.DamperOilVolumeM3 * Damper.Oil.Spec.ThermalExpansionPerK * (OilTempK - Spec.AirGap.FillTempK);
		const double Compression = std::max(0.0, Spec.CompensatorPreloadM + Displaced / CompensatorAreaM2);
		return AirPa + Spec.CompensatorRateNPerM * Compression / CompensatorAreaM2;
	}

	double FForkLeg::OilLockForce(double TravelM, double VelocityMs, double OilTempK) const
	{
		const double Engaged = TravelM - (Spec.TravelM - Spec.OilLockLengthM);
		if (!(Engaged > 0.0) || !(VelocityMs > 0.0))
		{
			return 0.0;                                   // only while being pushed in; it refills freely
		}
		const double Frac = std::min(1.0, Engaged / Spec.OilLockLengthM);
		const double Gap = Spec.OilLockClearanceStartM + (Spec.OilLockClearanceEndM - Spec.OilLockClearanceStartM) * Frac;
		const FRestriction Ring = SlotGap(KPi * Spec.OilLockCupDiameterM, Gap, Engaged, KSharpEdgeCd);
		const FFlowLaw Law = RestrictionLaw(Ring, Damper.Oil.PropsAt(OilTempK));
		return Law.PressureFor(OilLockCupAreaM2 * VelocityMs) * OilLockCupAreaM2;
	}

	FForkLegForce FForkLeg::Force(const FForkLegState& State, double TravelM, double VelocityMs, double SideLoadN) const
	{
		FForkLegForce F;
		const double T = State.OilTempK;
		// Spring: preloaded at full extension.
		const double Deflection = Spec.SpringPreloadM + TravelM;
		F.SpringN = Spring.ForceAt(Deflection);
		F.bCoilBind = Deflection > Spring.BindDeflectionM;
		// Air above the oil.
		const FAirGapForce Air = AirGapForce(Spec.AirGap, TravelM, T);
		F.AirN = Air.ForceN;
		F.AirPressurePa = Air.PressurePa;
		// The cartridge: reservoir = compensator, outside = the leg's air.
		const double Reservoir = CompensatorPressurePa(TravelM, T, Air.PressurePa);
		const FDamperForce D = Damper.Force(VelocityMs, T, Reservoir, Air.PressurePa);
		F.CartridgeStaticN = D.ReservoirN;
		F.DampingN = D.DampingN;
		F.bCavitating = D.bCavitating;
		F.GasReleaseMarginPa = D.GasReleaseMarginPa;
		// Top-out spring.
		if (TravelM < Spec.TopOutLengthM)
		{
			F.TopOutN = -Spec.TopOutRateNPerM * (Spec.TopOutLengthM - TravelM);
		}
		F.OilLockN = OilLockForce(TravelM, VelocityMs, T);
		// Bushings: the side load at the axle levers on the two bushings.
		const double Overlap = Spec.BushingOverlapAtTopOutM + TravelM;
		const double Arm = std::max(0.0, Spec.AxleBelowLowerBushingAtTopOutM - TravelM);
		const double NormalSum = std::fabs(SideLoadN) * (Arm + (Arm + Overlap)) / Overlap;
		F.FrictionN = FrictionForce(Spec.Friction, VelocityMs, NormalSum);
		// Metal at the ends.
		if (TravelM < 0.0)
		{
			F.HardStopN = HardStopStiffnessNPerM * TravelM;
		}
		else if (TravelM > Spec.TravelM)
		{
			F.HardStopN = HardStopStiffnessNPerM * (TravelM - Spec.TravelM);
		}
		F.TotalN = F.SpringN + F.AirN + F.CartridgeStaticN + F.TopOutN + F.DampingN + F.OilLockN + F.FrictionN + F.HardStopN;
		F.DampingPowerW = D.PowerW + std::max(0.0, (F.OilLockN + F.FrictionN) * VelocityMs);
		return F;
	}

	void FForkLeg::Step(FForkLegState& State, double DissipatedPowerW, double AmbientK, double RoadSpeedMs, double Dt) const
	{
		State.OilTempK = ThermalStep(Spec.Thermal, ThermalCapacityJPerK, State.OilTempK, DissipatedPowerW, AmbientK, RoadSpeedMs, Dt);
	}

	void FFork::Derive()
	{
		Left.Spec = Spec.Left;
		Right.Spec = Spec.Right;
		Left.Derive();
		Right.Derive();
	}

	void FFork::SetClickers(double CompressionClicksOut, double ReboundClicksOut)
	{
		Left.SetClickers(CompressionClicksOut, ReboundClicksOut);
		Right.SetClickers(CompressionClicksOut, ReboundClicksOut);
	}

	FForkForce FFork::Force(const FForkState& State, double TravelM, double VelocityMs, double SideLoadN) const
	{
		FForkForce F;
		F.Left = Left.Force(State.Left, TravelM, VelocityMs, 0.5 * SideLoadN);
		F.Right = Right.Force(State.Right, TravelM, VelocityMs, 0.5 * SideLoadN);
		F.TotalN = F.Left.TotalN + F.Right.TotalN;
		return F;
	}

	void FFork::Step(FForkState& State, double LeftPowerW, double RightPowerW, double AmbientK, double RoadSpeedMs, double Dt) const
	{
		Left.Step(State.Left, LeftPowerW, AmbientK, RoadSpeedMs, Dt);
		Right.Step(State.Right, RightPowerW, AmbientK, RoadSpeedMs, Dt);
	}
}
