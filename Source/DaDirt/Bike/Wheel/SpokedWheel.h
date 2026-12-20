// SpokedWheel.h — the wheel as a prestressed structure: rim, spokes, hub flanges.
//
// A spoked wheel is a ring (the rim) held to the hub by 36 steel wires that
// are pulled tight before the wheel ever touches the ground. The rim carries
// that pull as hoop compression. When the ground pushes up on the rim, the
// spokes nearest the ground LOSE tension (they shorten a little) and that
// loss is what carries the load; the top spokes barely change. Nothing hangs
// from the top spokes. (Pippard & Francis 1931; Burgoyne & Dilmaghanian 1993;
// Gavin 1996.) A spoke that loses all of its pre-tension goes slack, and from
// then on the rim has to bend to carry the load: that is the failure mode the
// pre-tension exists to prevent.
//
// The model is a three-dimensional elastic frame, the same kind of analysis
// Gavin (1996) checked his strain-gauged wheels against: the rim is a ring of
// straight beam elements (axial, in-plane bending, out-of-plane bending,
// torsion), each spoke a bar from a fixed hub flange hole to the rim, with an
// optional geometric (prestress) stiffness that lets the same model find the
// pre-tension at which the wheel would buckle sideways ("taco"). It is solved
// once when a wheel is derived from its spec; per step the bike only reads
// the stiffnesses and the spoke influence table it leaves behind.
//
// Frame: the wheel frame is X forward, Y left (along the axle), Z up, origin
// at the axle centre, rim in the X-Z plane. The ground contact is the bottom
// of the rim (angle -90 deg). Spin is positive rolling forward (about +Y).
// docs/bike/Wheel.md sections 2-4 have the derivations and the sources.

#pragma once

#include "Bike/Common/BikeCommon.h"
#include "Bike/Wheel/WheelMath.h"

#include <vector>

namespace DaBike::Wheel
{
	// -----------------------------------------------------------------------
	// Rim
	// -----------------------------------------------------------------------

	/** The rim as built. Defaults: the reference 250's REAR rim (2027 YZ250F);
	 *  FrontRimSpec() gives the front. The section is modelled as a uniform-wall
	 *  U channel (spoke bed and two flanges) whose outline is the rim's and
	 *  whose wall thickness is set so that the section's mass matches the
	 *  published rim mass. Tags as in docs/bike/Reference250.md. */
	struct FRimSpec
	{
		/** Bead seat diameter, m. ETRTO / JIS nominal rim diameter code 19 = 19 in = 482.6 mm. [catalogue: ETRTO] */
		double BeadSeatDiameterM = 19.0 * KInchToM;
		/** Width between the flanges, m: the rim code's width (19 x 2.15). [manual, OSM 2027 p. 2-5; CAT27 "RIM (215-19)" 94421-19036-00] */
		double InnerWidthM = 2.15 * KInchToM;
		/** Flange tip height above the bead seat, m. [typical, confirm: measure a rim; MX MT rims 10-13 mm] */
		double FlangeHeightM = 11.0e-3;
		/** Overall radial depth of the section, flange tip to the underside of the spoke bed, m. [typical, confirm: measure; MX rims 20-24 mm] */
		double ProfileHeightM = 22.0e-3;
		/** Rim mass, kg. No rim maker publishes one. [catalogue: D.I.D DirtStar 19 in OEM rim 1,707 g, docs/SoilPhysics.md 6b; Warp 9 lists 1,941 g shipped; confirm by weighing the Yamaha rim] */
		double MassKg = 1.707;
		/** Aluminium alloy (7050-T6 class extrusion). [catalogue: ASM / MatWeb 7050-T7451: 2830 kg/m3, E 71.7 GPa, G 26.9 GPa, yield 469 MPa] */
		double DensityKgPerM3 = 2830.0;
		double YoungsModulusPa = 71.7e9;
		double ShearModulusPa = 26.9e9;
		double YieldStrengthPa = 469.0e6;
		/** Spoke holes. [typical, confirm: Reference250.md 6; the YZ450F 2021 OSM lists 72 spokes for the two wheels] */
		int HoleCount = 36;
	};

	/** What the rim's shape and mass give: the numbers the structure uses. */
	struct FRimSection
	{
		double WallThicknessM = 0.0;     // uniform wall that matches the published mass [derived]
		double AreaM2 = 0.0;
		double CentroidRadiusM = 0.0;    // radius of the section's centroid (neutral axis) [derived]
		double SpokeSeatRadiusM = 0.0;   // where the nipple heads bear: half the effective rim diameter (ERD) [derived]
		double FlangeTipRadiusM = 0.0;
		double UndersideRadiusM = 0.0;   // underside of the spoke bed
		double IzzM4 = 0.0;              // bending in the wheel plane (axis parallel to the axle)
		double IrrM4 = 0.0;              // bending out of the plane (axis along the radius)
		double JM4 = 0.0;                // torsion (open thin-walled section)
		double EffectiveRimDiameterM() const { return 2.0 * SpokeSeatRadiusM; }
	};

	FRimSection DeriveRimSection(const FRimSpec& Rim);

	// -----------------------------------------------------------------------
	// Spokes and nipples
	// -----------------------------------------------------------------------

	struct FSpokeSpec
	{
		/** Wire diameter, m. Rear: 0.165 in (4.19 mm, "heavy duty" 8 gauge). [catalogue: Buchanan's OEM-replacement kits for YZ125-450 1992-2026; confirm OEM gauge on the fiche] */
		double DiameterM = 0.165 * KInchToM;
		/** Steel spoke wire. [Gavin 1996 Table 2: 206 GPa; measured 210 GPa on his bridge] */
		double YoungsModulusPa = 206.0e9;
		/** [typical: carbon or stainless spoke steel 7,850-7,900 kg/m3] */
		double DensityKgPerM3 = 7850.0;
		/** Tensile strength of cold-drawn spoke wire. [typical, confirm: high-tensile spoke steel 1,000-1,300 MPa] */
		double UltimateStrengthPa = 1100.0e6;

		/** Nipple tightening torque, N m. [manual: YZ450F 2021 OSM p.59 and 2016 YZ250F OSM p.57, 2.5 N m front and rear; carry-over, confirm in the 2027 OSM] */
		double NippleTorqueNm = 2.5;
		/** Rolled thread on the spoke end, major diameter and pitch, m. [typical, confirm: a 4.2 mm MX spoke is rolled up to an M4.5 x 0.75 class thread] */
		double ThreadMajorDiameterM = 4.5e-3;
		double ThreadPitchM = 0.75e-3;
		/** Bearing face of the nipple head on its seat: outer diameter, m. [typical, confirm: 7-8 mm nipple heads] */
		double NippleSeatOuterDiameterM = 7.5e-3;
		/** Thread and seat friction coefficients for a greased steel-on-brass/aluminium joint. [VDI 2230 Part 1 Table A5: 0.10-0.16 lubricated; 0.14 used] */
		double ThreadFriction = 0.14;
		double SeatFriction = 0.14;
		/** Tension measured with a tensiometer, N; 0 = derive it from the nipple torque. */
		double MeasuredTensionN = 0.0;

		/** Length of spoke end that does not stretch (inside the nipple and the rim), m. Gavin measured 14.4 mm on a bicycle; an MX nipple is longer. [typical, confirm] */
		double RigidEndLengthM = 16.0e-3;
		/** Nipple mass, kg. [typical, confirm: brass MX nipple 5-7 g; aluminium 2-3 g] */
		double NippleMassKg = 6.0e-3;
	};

	// -----------------------------------------------------------------------
	// Hub (the parts of it the spokes see; mass and bearings are in WheelAssembly.h)
	// -----------------------------------------------------------------------

	struct FHubFlangeSpec
	{
		/** Diameter of the circle through the spoke holes on each flange, m. [typical, confirm: measure the hub] */
		double FlangeDiameterLeftM = 0.0;
		double FlangeDiameterRightM = 0.0;
		/** Axial distance from the rim's centre plane to each flange's spoke holes, m (both positive). [typical, confirm] */
		double FlangeOffsetLeftM = 0.0;
		double FlangeOffsetRightM = 0.0;
		/** Spoke hole diameter in the flange, m (enters the spoke-length formula). [typical: wire + 0.3 mm] */
		double SpokeHoleDiameterM = 4.3e-3;
		/** Lacing: how many spokes of the same flange each spoke crosses. [typical, confirm: count on the bike] */
		int Crosses = 3;
	};

	/** The whole spoked structure as built. Defaults: the reference REAR wheel. */
	struct FSpokedWheelSpec
	{
		FRimSpec Rim;
		FSpokeSpec Spoke;
		FHubFlangeSpec Hub;
		/** Rim elements between two spoke holes. 2 is converged to < 1 % (bench "spokes"). */
		int ElementsPerSpan = 2;
	};

	/** The reference front: 21 x 1.60 rim, its spokes and hub. */
	FSpokedWheelSpec FrontSpokedWheelSpec();
	/** The reference rear: 19 x 2.15 (the struct defaults). */
	FSpokedWheelSpec RearSpokedWheelSpec();

	// -----------------------------------------------------------------------
	// The structural model
	// -----------------------------------------------------------------------

	/** Everything the frame model needs, in plain stiffness terms, so a wheel
	 *  measured by someone else (Gavin's bicycle wheel) can be fed in directly. */
	struct FSpokedWheelStructure
	{
		int SpokeCount = 36;
		int Crosses = 3;
		int ElementsPerSpan = 2;
		double RimRadiusM = 0.0;         // neutral axis radius; spokes are taken to act there
		double RimEAN = 0.0;
		double RimEIzzNm2 = 0.0;         // in-plane bending
		double RimEIrrNm2 = 0.0;         // out-of-plane bending
		double RimGJNm2 = 0.0;           // torsion
		double RimAreaM2 = 0.0;          // for the torsional geometric term
		double RimIzzPlusIrrM4 = 0.0;
		double FlangeRadiusLeftM = 0.0;
		double FlangeRadiusRightM = 0.0;
		double FlangeOffsetLeftM = 0.0;
		double FlangeOffsetRightM = 0.0;
		double SpokeAreaM2 = 0.0;
		double SpokeModulusPa = 0.0;
		double SpokeRigidEndM = 0.0;
		double TensionLeftN = 0.0;
		double TensionRightN = 0.0;
	};

	/** One spoke, laid out. Spoke I sits at rim hole I; even I is on the left flange. */
	struct FSpokeLayout
	{
		int RimNode = 0;
		bool bLeft = true;
		/** +1: the hub hole sits at a larger angle than the rim hole (behind it in forward spin); such a spoke gains tension under braking, when the hub is held back. -1: gains under drive. */
		int Direction = 1;
		double RimAngleRad = 0.0;        // from +X toward +Z; the contact is at -pi/2
		FVec3 RimPoint;
		FVec3 HubPoint;
		FVec3 UnitToHub;                 // rim -> hub
		double LengthM = 0.0;            // rim neutral axis to hub hole
		double ElasticLengthM = 0.0;     // LengthM minus the rigid end
		double AxialStiffnessNPerM = 0.0;
		double PreTensionN = 0.0;
	};

	/** A load on the rim at the ground contact and what the wheel does with it. */
	struct FWheelLoadCase
	{
		FVec3 LoadN;                     // force the ground puts on the rim through the tyre (wheel frame)
		int CentreNode = 0;              // rim node at the middle of the contact (0 = bottom spoke hole)
		double SpreadHalfAngleRad = 0.0; // the tyre spreads the load over +/- this arc, elliptically (0 = point load)
		bool bPrestressStiffness = true; // include the geometric stiffness of the pre-tension (second order)
		bool bAllowSlack = true;         // a spoke that would go into compression goes slack instead
		/** Optional explicit share of the load per rim node, centred on CentreNode
		 *  (odd count, nodes CentreNode - n/2 .. + n/2); overrides the spread. */
		std::vector<double> NodeShares;
	};

	struct FWheelLoadResult
	{
		std::vector<double> TensionN;    // total tension of each spoke, N (0 if slack)
		std::vector<double> DeltaN;      // change from the pre-tension
		int SlackCount = 0;
		int Iterations = 0;
		bool bSolved = false;
		double DisplacementM = 0.0;      // rim displacement at the contact along the load (load-weighted)
		double StiffnessNPerM = 0.0;     // |load| / displacement
	};

	class FSpokedWheelModel
	{
	public:
		/** Lays the wheel out and assembles the rim. False if the structure is degenerate. */
		bool Build(const FSpokedWheelStructure& InStructure);

		FWheelLoadResult Solve(const FWheelLoadCase& Case) const;

		/** Several linear cases (every spoke taut, no slack test) on one factorisation:
		 *  what deriving a wheel uses. The cases' bPrestressStiffness and bAllowSlack are ignored. */
		std::vector<FWheelLoadResult> SolveLinear(const std::vector<FWheelLoadCase>& Cases, bool bPrestressStiffness) const;

		/** Multiple of the pre-tension at which the prestressed wheel loses
		 *  stiffness (buckles), found by bisection on positive-definiteness. */
		double BucklingTensionScale() const;

		const std::vector<FSpokeLayout>& Spokes() const { return SpokeList; }
		const FSpokedWheelStructure& Structure() const { return S; }
		int NodeCount() const { return static_cast<int>(NodePos.size()); }
		/** Rim hoop compression from the pre-tension, N (positive = compression). */
		double RimCompressionN() const { return HoopCompressionN; }
		/** The rim node at the bottom of spoke hole I. */
		int SpokeNode(int SpokeIndex) const { return SpokeIndex * S.ElementsPerSpan; }

	private:
		void AddRim(std::vector<double>& K, double ElasticScale, double GeometricScale) const;
		void AddSpoke(std::vector<double>& K, const FSpokeLayout& Spoke, double ElasticScale, double TensionForGeometryN) const;
		std::vector<double> LoadWeights(const FWheelLoadCase& Case) const;
		void Measure(const FWheelLoadCase& Case, const std::vector<double>& W, const std::vector<double>& U, FWheelLoadResult& Res) const;
		bool FactorAt(double TensionScale) const;

		FSpokedWheelStructure S;
		std::vector<FVec3> NodePos;
		std::vector<FSpokeLayout> SpokeList;
		double HoopCompressionN = 0.0;
		int Dofs = 0;
	};

	// -----------------------------------------------------------------------
	// Closed forms (cross-checks and the doc's explanations)
	// -----------------------------------------------------------------------

	/** The standard spoke-length formula: from the flange hole to the spoke
	 *  seat at the effective rim diameter, for a pattern of Crosses crossings
	 *  on SpokeCount spokes, less half the flange hole. */
	double SpokeLengthM(double ErdM, double FlangeDiameterM, double FlangeOffsetM, int Crosses, int SpokeCount, double FlangeHoleDiameterM);

	/** Tension a nipple torque gives (ISO 16047 / VDI 2230 torque-tension
	 *  relation: T = F (0.16 P + 0.58 mu_t d2 + mu_b r_b)). */
	double NippleTorqueToTensionN(const FSpokeSpec& Spoke);

	/** Spoke foundation stiffness per length of rim, N/m^2 (Gavin 1996 eq. 5). */
	double SpokeFoundationStiffness(const FSpokedWheelStructure& S);

	/** Radial stiffness of a ring on an elastic foundation, fixed at the centre,
	 *  point-loaded (Hetenyi 1946, as used by Gavin 1996 eq. 6-9), N/m. */
	double HetenyiRadialStiffnessNPerM(double RimRadiusM, double FoundationNPerM2, double EIzzNm2);

	// -----------------------------------------------------------------------
	// Derived wheel and its runtime table
	// -----------------------------------------------------------------------

	/** Spoke tension at any wheel angle and contact load, read from influence
	 *  lines the frame model computed at derive time. Linear: valid while no
	 *  spoke is slack, and it says so when one would be. Microseconds. */
	struct FSpokeInfluence
	{
		int SpokeCount = 0;
		std::vector<double> PreTensionN;              // per spoke
		/** dT/dF for spoke I with the contact centred on spoke hole C, for C = 0..3
		 *  (the lacing repeats every 4 holes); [C][I], N per N. Radial is a load
		 *  pushing the rim up toward the hub; tangential pushes it backward (-X,
		 *  braking); lateral pushes it left (+Y). */
		std::vector<double> RadialPerN[4];
		std::vector<double> TangentialPerN[4];
		std::vector<double> LateralPerN[4];

		/** Tension of spoke I with the wheel turned WheelAngleRad (forward spin
		 *  positive) from the reference position, under contact loads, N. */
		double TensionN(int SpokeIndex, double WheelAngleRad, double RadialN, double TangentialN, double LateralN) const;
		/** The lowest tension of any spoke right now (negative = slack in reality). */
		double MinTensionN(double WheelAngleRad, double RadialN, double TangentialN, double LateralN) const;
	};

	struct FSpokedWheelDerived
	{
		FRimSection Rim;
		FSpokedWheelStructure Structure;
		double SpokeLengthLeftM = 0.0;            // formula length to the ERD seat (what you would order)
		double SpokeLengthRightM = 0.0;
		double BracingAngleLeftRad = 0.0;
		double BracingAngleRightRad = 0.0;
		double TorqueTensionN = 0.0;              // what the nipple torque gives
		double PreTensionLeftN = 0.0;
		double PreTensionRightN = 0.0;
		double SpokeStressPa = 0.0;               // highest pre-tension over the wire area
		double RimHoopCompressionN = 0.0;
		double RimHoopStressPa = 0.0;
		double RadialStiffnessNPerM = 0.0;        // at the contact, tyre-spread load, prestressed
		double LateralStiffnessNPerM = 0.0;
		double TangentialStiffnessNPerM = 0.0;
		double BucklingTensionScale = 0.0;        // pre-tension multiple at which it tacos
		double FirstSlackRadialLoadN = 0.0;       // ground load at which the first spoke goes slack (linear, exact up to that point)
		double SpokesMassKg = 0.0;                // 36 wires
		double NipplesMassKg = 0.0;
		double SpokesPolarInertiaKgM2 = 0.0;      // wires and nipples about the axle
		double SpokesDiametralInertiaKgM2 = 0.0;
		FSpokeInfluence Influence;
		FSpokedWheelModel Model;
	};

	/** Builds the structure, solves the reference load cases and fills the
	 *  runtime table. ContactSpreadHalfAngleRad: half the arc of rim the tyre
	 *  spreads the ground load over (from the tyre's patch at its static load). */
	FSpokedWheelDerived DeriveSpokedWheel(const FSpokedWheelSpec& Spec, double ContactSpreadHalfAngleRad);

	/** The plain stiffness description of a spec (used by DeriveSpokedWheel). */
	FSpokedWheelStructure MakeStructure(const FSpokedWheelSpec& Spec, const FRimSection& Section, double TensionLeftN, double TensionRightN);
}
