// WheelAssembly.cpp — a whole wheel's mass and inertia, part by part. Engine-free.
// docs/bike/Wheel.md section 6.

#include "Bike/Wheel/WheelAssembly.h"

#include <algorithm>
#include <string>

namespace DaBike::Wheel
{
	FWheelSpec RearWheelSpec(const FBikeReference& Bike)
	{
		FWheelSpec W;
		W.Name = "rear";
		W.Structure = RearSpokedWheelSpec();
		W.Tyre = RearTyreSpec();
		W.Brake = RearBrakeSpec();
		// Rear hub: the struct defaults. Disc on the right, sprocket on the left.
		W.Hub.DiscOffsetM = -0.060;      // [typical, confirm]
		W.bHasSprocket = true;
		W.StaticLoadN = Bike.RearStaticN();
		return W;
	}

	FWheelSpec FrontWheelSpec(const FBikeReference& Bike)
	{
		FWheelSpec W;
		W.Name = "front";
		W.Structure = FrontSpokedWheelSpec();
		W.Tyre = FrontTyreSpec();
		W.Brake = FrontBrakeSpec();
		W.Hub.MassKg = 0.60;                         // [typical, confirm: weigh the YZ front hub]
		W.Hub.BarrelOuterRadiusM = 0.028;            // [typical, confirm]
		W.Hub.BarrelLengthM = 0.095;                 // [typical, confirm]
		W.Hub.BearingCount = 2;                      // [manual: YZ450F 2021 OSM p.119]
		W.Hub.Bearing = FBearingSpec{ "6004-2RS", 20.0e-3, 42.0e-3, 12.0e-3, 0.069, 2 };   // [typical, confirm on the fiche]
		W.Hub.AxleMassKg = 0.40;                     // [typical, confirm]
		W.Hub.AxleLengthM = 0.270;                   // [typical, confirm]
		W.Hub.AxleDiameterM = 20.0e-3;               // [typical, confirm; the nut is M18, manual]
		W.Hub.SpacersMassKg = 0.08;                  // [typical, confirm]
		W.Hub.DiscOffsetM = 0.055;                   // disc on the left [typical, confirm]
		W.Hub.FastenersMassKg = 0.05;                // 6 x M6 disc bolts [manual: count; mass typical]
		W.Hub.FastenersRadiusM = 0.050;
		W.bHasSprocket = false;
		W.StaticLoadN = Bike.FrontStaticN();
		return W;
	}

	namespace WheelAssemblyDetail
	{
		FMassItem Ring(const char* Name, double MassKg, double RadiusM, double AxialOffsetM, double AxialWidthM)
		{
			FMassItem I;
			I.Name = Name;
			I.MassKg = MassKg;
			I.PolarKgM2 = MassKg * RadiusM * RadiusM;
			I.DiametralKgM2 = MassKg * (0.5 * RadiusM * RadiusM + AxialWidthM * AxialWidthM / 12.0 + AxialOffsetM * AxialOffsetM);
			return I;
		}

		FMassItem Annulus(const char* Name, double MassKg, double InnerM, double OuterM, double AxialOffsetM, double AxialLengthM)
		{
			FMassItem I;
			I.Name = Name;
			I.MassKg = MassKg;
			const double R2 = InnerM * InnerM + OuterM * OuterM;
			I.PolarKgM2 = 0.5 * MassKg * R2;
			I.DiametralKgM2 = MassKg * (0.25 * R2 + AxialLengthM * AxialLengthM / 12.0 + AxialOffsetM * AxialOffsetM);
			return I;
		}
	}

	FWheelDerived DeriveWheel(const FWheelSpec& Spec)
	{
		using WheelAssemblyDetail::Annulus;
		using WheelAssemblyDetail::Ring;
		FWheelDerived W;
		W.Spec = Spec;
		const FRimSpec& RimSpec = Spec.Structure.Rim;
		W.Tyre = DeriveTyre(Spec.Tyre, RimSpec.FlangeHeightM, RimSpec.InnerWidthM);
		const FTyreLoaded Static = TyreUnderLoad(W.Tyre, Spec.Tyre.PressurePa, 0.0, Spec.StaticLoadN);
		W.StaticDeflectionM = Static.DeflectionM;
		// The beads hand the ground load to the rim over the arc the patch spans
		// (Burgoyne & Dilmaghanian 1993: through the loss of sidewall tension).
		W.Structure = DeriveSpokedWheel(Spec.Structure, Static.PatchHalfAngleRad);
		W.Tyre.RimStrikeStiffnessNPerM = W.Structure.RadialStiffnessNPerM;
		W.Brake = DeriveBrake(Spec.Brake);

		// --- mass, part by part ----------------------------------------------------
		std::vector<FMassItem>& Items = W.Mass.Items;
		const FRimSection& Rim = W.Structure.Rim;
		{
			FMassItem T;
			T.Name = "tyre";
			T.MassKg = Spec.Tyre.MassKg;
			T.PolarKgM2 = W.Tyre.PolarInertiaKgM2 - W.Tyre.TubePolarInertiaKgM2;
			T.DiametralKgM2 = W.Tyre.DiametralInertiaKgM2 - W.Tyre.TubeDiametralInertiaKgM2;
			Items.push_back(T);
			FMassItem Tube;
			Tube.Name = "tube";
			Tube.MassKg = Spec.Tyre.TubeMassKg;
			Tube.PolarKgM2 = W.Tyre.TubePolarInertiaKgM2;
			Tube.DiametralKgM2 = W.Tyre.TubeDiametralInertiaKgM2;
			Items.push_back(Tube);
		}
		Items.push_back(Ring("rim", RimSpec.MassKg, Rim.CentroidRadiusM, 0.0, RimSpec.InnerWidthM + 2.0 * Rim.WallThicknessM));
		Items.push_back(Ring("rim lock + strip", Spec.RimLockCount * Spec.RimLockMassKg + Spec.RimStripMassKg, Rim.SpokeSeatRadiusM, 0.0, 0.0));
		{
			FMassItem S;
			S.Name = "spokes + nipples";
			S.MassKg = W.Structure.SpokesMassKg + W.Structure.NipplesMassKg;
			S.PolarKgM2 = W.Structure.SpokesPolarInertiaKgM2;
			S.DiametralKgM2 = W.Structure.SpokesDiametralInertiaKgM2;
			Items.push_back(S);
		}
		{
			// Hub shell: a barrel from the bearing bores out, and two flanges from
			// the barrel to just past the spoke holes (a flange rim of one hole diameter and a half).
			const FHubSpec& H = Spec.Hub;
			const FHubFlangeSpec& F = Spec.Structure.Hub;
			const double Mb = H.MassKg * H.BarrelMassShare;
			const double Mf = 0.5 * H.MassKg * (1.0 - H.BarrelMassShare);
			const double Ri = 0.5 * H.Bearing.OuterDiameterM;
			FMassItem Barrel = Annulus("hub barrel", Mb, Ri, H.BarrelOuterRadiusM, 0.0, H.BarrelLengthM);
			const double Margin = 1.5 * F.SpokeHoleDiameterM;
			FMassItem FlL = Annulus("hub flange", Mf, H.BarrelOuterRadiusM, 0.5 * F.FlangeDiameterLeftM + Margin, F.FlangeOffsetLeftM, 0.0);
			FMassItem FlR = Annulus("hub flange", Mf, H.BarrelOuterRadiusM, 0.5 * F.FlangeDiameterRightM + Margin, F.FlangeOffsetRightM, 0.0);
			FMassItem Hub;
			Hub.Name = "hub shell";
			Hub.MassKg = Barrel.MassKg + FlL.MassKg + FlR.MassKg;
			Hub.PolarKgM2 = Barrel.PolarKgM2 + FlL.PolarKgM2 + FlR.PolarKgM2;
			Hub.DiametralKgM2 = Barrel.DiametralKgM2 + FlL.DiametralKgM2 + FlR.DiametralKgM2;
			Items.push_back(Hub);
			Items.push_back(Annulus("bearings", H.BearingCount * H.Bearing.MassKg, 0.5 * H.Bearing.BoreM, 0.5 * H.Bearing.OuterDiameterM, 0.0, H.BarrelLengthM));
			Items.push_back(Ring("disc/sprocket bolts", H.FastenersMassKg, H.FastenersRadiusM, H.DiscOffsetM, 0.0));
		}
		{
			FMassItem D;
			D.Name = "brake disc";
			D.MassKg = W.Brake.DiscMassKg;
			D.PolarKgM2 = W.Brake.DiscPolarInertiaKgM2;
			D.DiametralKgM2 = W.Brake.DiscDiametralInertiaKgM2 + D.MassKg * Square(Spec.Hub.DiscOffsetM);
			Items.push_back(D);
		}
		if (Spec.bHasSprocket)
		{
			const FSprocketSpec& Sp = Spec.Sprocket;
			Items.push_back(Annulus("sprocket", Sp.MassKg, Sp.InnerRadiusM, Sp.PitchRadiusM(), Sp.OffsetM, 0.0));
		}
		{
			const FHubSpec& H = Spec.Hub;
			FMassItem Axle;
			Axle.Name = "axle";
			Axle.MassKg = H.AxleMassKg;
			Axle.PolarKgM2 = 0.125 * H.AxleMassKg * Square(H.AxleDiameterM);
			Axle.DiametralKgM2 = H.AxleMassKg * (Square(H.AxleLengthM) / 12.0 + Square(H.AxleDiameterM) / 16.0);
			Axle.bRotates = false;
			Items.push_back(Axle);
			FMassItem Spacers = Ring("collars/spacers", H.SpacersMassKg, 0.5 * H.AxleDiameterM + 4.0e-3, 0.5 * H.BarrelLengthM, 0.0);
			Spacers.bRotates = false;
			Items.push_back(Spacers);
		}

		for (const FMassItem& I : Items)
		{
			W.Mass.TotalMassKg += I.MassKg;
			W.Mass.AssemblyDiametralKgM2 += I.DiametralKgM2;
			if (I.bRotates)
			{
				W.Mass.RotatingMassKg += I.MassKg;
				W.Mass.PolarInertiaKgM2 += I.PolarKgM2;
				W.Mass.DiametralInertiaKgM2 += I.DiametralKgM2;
			}
		}

		// Wheel hop on the tyre alone: the tyre spring against the wheel's own
		// mass. The real hop adds the fork lowers or the swingarm share (Suspension, Chassis).
		const double K = W.Tyre.StiffnessNPerM;
		const double Omega = std::sqrt(K / W.Mass.TotalMassKg);
		W.WheelHopHz = Omega / (2.0 * KPi);
		W.TyreDampingNsPerM = CarcassDampingNsPerM(W.Tyre, Spec.Tyre.PressurePa, Omega);
		return W;
	}

	FWheelInertia WheelInertiaWithMud(const FWheelMassProps& Mass, const FTyreMud& Mud)
	{
		FWheelInertia I;
		const double M = std::max(Mud.MassKg, 0.0);
		const double R2 = Mud.RadiusM * Mud.RadiusM;
		I.MassKg = Mass.TotalMassKg + M;
		I.PolarKgM2 = Mass.PolarInertiaKgM2 + M * R2;
		I.DiametralKgM2 = Mass.DiametralInertiaKgM2 + 0.5 * M * R2;
		return I;
	}

	double BearingDragTorqueNm(const FHubSpec& Hub, double RadialLoadN)
	{
		const int N = std::max(Hub.BearingCount, 1);
		const double PerBearing = std::fabs(RadialLoadN) / N;
		const double Rolling = N * 0.5 * Hub.BearingFrictionCoefficient * PerBearing * Hub.Bearing.BoreM;
		const double Seals = N * Hub.Bearing.ContactSeals * Hub.BearingSealTorqueNm + Hub.HubSealCount * Hub.HubSealTorqueNm;
		return Rolling + Seals;
	}
}

// ===========================================================================
// Bench: masses and inertias
// ===========================================================================

#include <cstdio>

DABIKE_BENCH(WheelMass, "wheelmass", "wheel mass and inertia part by part, gyroscopic moments, mud, bearing drag")
{
	using namespace DaBike;
	using namespace DaBike::Wheel;
	const FBikeReference Bike;
	double Total[2] = {}, Polar[2] = {};
	for (int Which = 0; Which < 2; ++Which)
	{
		const bool bFront = Which == 0;
		const FWheelDerived W = DeriveWheel(bFront ? FrontWheelSpec(Bike) : RearWheelSpec(Bike));
		const double R = W.Tyre.OuterRadiusM;
		B.Section(bFront ? "front wheel, part by part" : "rear wheel, part by part");
		B.Printf("  part                 mass kg   spin I kg m2   diametral I kg m2   spins");
		double OuterShare = 0.0;
		for (const FMassItem& I : W.Mass.Items)
		{
			B.Printf("  %-20s %6.3f     %8.5f        %8.5f          %s", I.Name, I.MassKg, I.PolarKgM2, I.DiametralKgM2, I.bRotates ? "yes" : "no (clamped)");
			const std::string N = I.Name;
			if (N == "tyre" || N == "tube" || N == "rim")
			{
				OuterShare += I.PolarKgM2;
			}
		}
		OuterShare /= W.Mass.PolarInertiaKgM2;
		B.Printf("  total %.2f kg (spinning %.2f kg); spin inertia %.4f kg m2 = %.2f m R^2 (R = %.1f mm); diametral %.4f kg m2 (spinning parts)",
			W.Mass.TotalMassKg, W.Mass.RotatingMassKg, W.Mass.PolarInertiaKgM2, W.Mass.PolarInertiaKgM2 / (W.Mass.TotalMassKg * R * R), R * 1000.0, W.Mass.DiametralInertiaKgM2);
		const double DwMass = bFront ? 8.0 : 11.7;
		B.Printf("  ADirtWheel: %.1f kg and 0.8 m R^2 = %.4f kg m2; this build-up gives %.0f %% of that inertia",
			DwMass, 0.8 * DwMass * R * R, 100.0 * W.Mass.PolarInertiaKgM2 / (0.8 * DwMass * R * R));
		Total[Which] = W.Mass.TotalMassKg;
		Polar[Which] = W.Mass.PolarInertiaKgM2;
		char Name[96];
		if (bFront)
		{
			B.Printf("  (ADirtWheel's 8.0 kg front was never itemised in docs/SoilPhysics.md 6b, so it is not a check; this build-up is %.1f kg,"
				" the rim and disc masses being the soft numbers)", W.Mass.TotalMassKg);
		}
		else
		{
			B.Check("rear wheel mass vs ADirtWheel's itemised 11.7 kg", W.Mass.TotalMassKg, 0.9 * DwMass, 1.1 * DwMass, "kg",
				"docs/SoilPhysics.md 6b: tyre 5.5, tube 1.0, rim 1.7, hub 1.06, spokes 0.9, sprocket 0.5, disc 0.4, axle and spacers 0.6");
		}
		std::snprintf(Name, sizeof(Name), "%s: tyre + tube + rim share of the spin inertia", bFront ? "front" : "rear");
		B.Check(Name, OuterShare, 0.80, 0.97, "", "docs/SoilPhysics.md 6b: tyre, tube and rim sit at the radius");
		B.Printf("  tyre on the wheel: static deflection %.1f mm, hop on the tyre alone %.1f Hz, tyre damping %.0f N s/m",
			W.StaticDeflectionM * 1000.0, W.WheelHopHz, W.TyreDampingNsPerM);
		const double Drag = BearingDragTorqueNm(W.Spec.Hub, W.Spec.StaticLoadN);
		const double DragRolling = Drag - (W.Spec.Hub.BearingCount * W.Spec.Hub.Bearing.ContactSeals * W.Spec.Hub.BearingSealTorqueNm + W.Spec.Hub.HubSealCount * W.Spec.Hub.HubSealTorqueNm);
		B.Printf("  bearings %d x %s: rolling %.4f N m at the static load + seals %.2f N m = %.2f N m (%.2f N at the tyre)",
			W.Spec.Hub.BearingCount, W.Spec.Hub.Bearing.Designation, DragRolling, Drag - DragRolling, Drag, Drag / R);

		B.Printf("  gyroscope:   speed    spin       I omega       moment at 1 rad/s of steer or roll");
		const double Speeds[4] = { 20.0, 40.0, 60.0, 80.0 };
		for (double Kmh : Speeds)
		{
			const double V = Kmh * KKmhToMs;
			const double Omega = V / W.Tyre.OuterRadiusM;
			B.Printf("               %3.0f km/h  %5.1f rad/s  %6.2f N m s    %6.1f N m", Kmh, Omega, W.Mass.PolarInertiaKgM2 * Omega,
				GyroscopicMomentNm(W.Mass.PolarInertiaKgM2, Omega, 1.0));
		}
		// Mud: a ring of mass at the knob roots (what DirtMud returns as MassKg at RadiusM).
		B.Printf("  mud on the tyre (DirtMud: MassKg at RadiusM, here at the knob roots):");
		const double MudMasses[3] = { 0.5, 1.5, 3.0 };
		for (double Mm : MudMasses)
		{
			FTyreMud Mud;
			Mud.MassKg = Mm;
			Mud.RadiusM = R - W.Spec.Tyre.KnobHeightM;
			const FWheelInertia I = WheelInertiaWithMud(W.Mass, Mud);
			B.Printf("    %.1f kg -> wheel %.2f kg, spin I %.4f kg m2 (+%.0f %%), gyro moment at 60 km/h and 1 rad/s %.1f N m",
				Mm, I.MassKg, I.PolarKgM2, 100.0 * (I.PolarKgM2 / W.Mass.PolarInertiaKgM2 - 1.0), GyroscopicMomentNm(I.PolarKgM2, 60.0 * KKmhToMs / R, 1.0));
		}
		if (!bFront)
		{
			// Yamaha: the 2027 rear brake (disc 240 -> 220 mm, smaller caliper and master) is 180 g lighter.
			FBrakeSpec Old = RearBrakeSpec();
			Old.Disc.OuterDiameterM = 0.240;
			const double Delta = DeriveBrake(Old).DiscMassKg - W.Brake.DiscMassKg;
			B.Printf("  rear disc: %.3f kg at 220 mm; the same disc at 240 mm %.3f kg: %.0f g lighter", W.Brake.DiscMassKg, W.Brake.DiscMassKg + Delta, Delta * 1000.0);
			B.Check("rear disc mass saved going 240 -> 220 mm", Delta, 0.08, 0.18, "kg", "Yamaha Japan 2027: the whole rear brake system is 180 g lighter");
		}
	}
	B.Section("both wheels");
	B.Printf("  unsprung wheels %.1f kg together; spin inertia front %.3f, rear %.3f kg m2", Total[0] + Total[1], Polar[0], Polar[1]);
}
