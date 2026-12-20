// DaDirt — mud on the tyre: wet soil that packs between the knobs, rides round
// on the wheel, dries there, and is flung off. docs/SoilPhysics.md section 6c.
//
// Plain C++ on purpose, with no Unreal types, so that the test wheel
// (DirtWheel) and the bike's own wheel (Source/BikeLab, an engine-free library)
// can both call it with plain numbers and own the state themselves. This file
// is the soil's side of the story: how strongly the soil sticks to rubber, how
// strong the soil itself is, and so how much the tread takes, holds and lets
// go. Moving the dirt (scooping it from the ground onto the tyre, keeping it in
// the audit, throwing it as parcels) is the Dirtbox's job; this only says how
// much and where.
//
// The physics, in four lines:
//   - A soil's consistency is set by its liquidity index I_L = (w - w_P) / (w_L - w_P),
//     where w is the gravimetric water content and w_P, w_L the Atterberg plastic
//     and liquid limits. Undrained strength s_u = 170 kPa x exp(-4.6 I_L): 170 at
//     the plastic limit, 1.7 at the liquid limit (Wood 1990).
//   - Adhesion of soil to tyre rubber is very low below the plastic limit, peaks at
//     the liquid limit (18 kPa for a silt, 34.5 for a 50 % clay) and falls past it
//     (rubber-soil pull-off tests, Coatings 15 (2025) 375).
//   - Where the tread meets the ground and lifts off, the soil parts at its weakest
//     plane: if the soil is weaker than its grip on the rubber it tears inside
//     itself and the tread keeps what was pressed into it. That is the pick-up.
//   - What the tread holds is held by min(adhesion, the mud's own strength) over
//     the area it touches (the void floor, and the knob walls); the wheel pulls it
//     off with (omega^2 r + g) times its mass. Past the balance it is flung.
#pragma once

#include <algorithm>
#include <cmath>

namespace DirtMud
{
	/** Specific gravity of the grains (quartz and feldspar): 2.65 g/cm3 of solid. */
	constexpr float GrainDensity = 2.65f;
	constexpr float WaterKgM3 = 1000.0f;
	constexpr float GravityMs2 = 9.81f;
	constexpr float Pi = 3.14159265f;

	/** Undrained strength at the plastic limit, kPa; a hundred times that at the liquid limit (Wood 1990, "Soil Behaviour and Critical State Soil Mechanics"). */
	constexpr float StrengthAtPlasticLimitKPa = 170.0f;
	constexpr float StrengthDecay = 4.6f;     // ln(100): 170 kPa at I_L = 0, 1.7 kPa at I_L = 1

	inline float Clamp(float X, float Lo, float Hi) { return std::min(std::max(X, Lo), Hi); }

	/** The soil, as the mud needs it. FDirtSoil gives these (DirtMudSoil in DirtSimTypes.h). */
	struct FSoil
	{
		float PlasticLimit = 0.0f;     // gravimetric water content as a fraction (0.19 = 19 %); w_L <= w_P means non-plastic
		float LiquidLimit = 0.0f;
		float PeakAdhesionKPa = 0.0f;  // normal adhesion to tyre rubber at the liquid limit

		bool IsPlastic() const { return LiquidLimit - PlasticLimit > 1e-3f; }
	};

	/** Gravimetric water content (mass of water over mass of solids) at a saturation and porosity. */
	inline float WaterContent(float Saturation, float Porosity)
	{
		const float N = Clamp(Porosity, 0.05f, 0.95f);
		return std::max(Saturation, 0.0f) * (N / (1.0f - N)) / GrainDensity;
	}

	/** Liquidity index: 0 at the plastic limit, 1 at the liquid limit. A non-plastic soil has none (returns -1). */
	inline float LiquidityIndex(const FSoil& Soil, float WaterContentFraction)
	{
		if (!Soil.IsPlastic())
		{
			return -1.0f;
		}
		return (WaterContentFraction - Soil.PlasticLimit) / (Soil.LiquidLimit - Soil.PlasticLimit);
	}

	/** Undrained shear strength, kPa, from the liquidity index. Capped at the plastic limit's value. */
	inline float UndrainedStrengthKPa(float IL)
	{
		return StrengthAtPlasticLimitKPa * std::exp(-StrengthDecay * std::max(IL, 0.0f));
	}

	/**
	 * Normal adhesion to tyre rubber, kPa. Zero at and below the plastic limit,
	 * rising to the peak at the liquid limit (the measured shape), and falling
	 * past it as free water lubricates the interface: the fall is ASSUMED linear
	 * to nothing a whole plasticity index past the liquid limit, because the
	 * measurements stop at "it decreases" (docs/SoilPhysics.md 6c).
	 */
	inline float AdhesionKPa(const FSoil& Soil, float IL)
	{
		if (!Soil.IsPlastic() || IL <= 0.0f)
		{
			return 0.0f;
		}
		const float Shape = (IL <= 1.0f) ? IL : std::max(2.0f - IL, 0.0f);
		return Soil.PeakAdhesionKPa * Shape;
	}

	/** Bulk density of a soil, kg/m3: grains plus the water in its pores. */
	inline float BulkDensityKgM3(float Saturation, float Porosity)
	{
		const float N = Clamp(Porosity, 0.05f, 0.95f);
		return WaterKgM3 * (GrainDensity * (1.0f - N) + Clamp(Saturation, 0.0f, 1.0f) * N);
	}

	/** The tread, as plain numbers. */
	struct FTread
	{
		float RadiusM = 0.34f;          // outside radius, over the knobs
		float TreadWidthM = 0.105f;     // across the blocks
		float KnobHeightM = 0.019f;
		float LandRatio = 0.20f;        // block tops over tread area
		float KnobWidthM = 0.022f;      // a block's side: sets how much knob wall the mud in a void grips

		float TreadAreaM2() const { return 2.0f * Pi * RadiusM * TreadWidthM; }
		float VoidShare() const { return Clamp(1.0f - LandRatio, 0.05f, 0.95f); }
		/** Knob wall per unit of tread area, per metre of depth: a square block of side k at land ratio L has 4 L / k. */
		float WallPerDepth() const { return 4.0f * Clamp(LandRatio, 0.0f, 0.95f) / std::max(KnobWidthM, 0.002f); }
		/** The gap between blocks: a block pitch k / sqrt(L) less the block. */
		float GapM() const { return std::max(KnobWidthM * (1.0f / std::sqrt(Clamp(LandRatio, 0.02f, 0.95f)) - 1.0f), 0.002f); }
	};

	/** What the contact is doing this step. */
	struct FContact
	{
		bool bOnGround = false;
		float ContactWidthM = 0.0f;
		/** How far the tyre is in the ground: the depth the knobs press the soil into the tread. */
		float SinkageM = 0.0f;
		FSoil Soil;
		/** Saturation and porosity of the ground the knobs are in. */
		float Saturation = 0.0f;
		float Porosity = 0.45f;
	};

	/** The mud on one tyre. The caller owns it and hands it to Step every substep. */
	struct FMudOnTyre
	{
		// --- the state ---------------------------------------------------------------
		/** Solid cm3 of grains on the tyre: the audited quantity. The Dirtbox's GPU ledger is the truth; this is the wheel's running estimate. */
		float SolidCm3 = 0.0f;
		/** Porosity and saturation of the mud as it sits in the tread. */
		float Porosity = 0.45f;
		float Saturation = 0.0f;
		/** Whose mud it is: the ground it came from, mixed by volume. */
		FSoil Soil;

		// --- derived by Step, for the wheel --------------------------------------------
		float MassKg = 0.0f;               // grains and the water in their pores
		float RadiusM = 0.0f;              // where that mass sits: its centroid's radius from the axle
		float EffectiveKnobHeightM = 0.0f; // how far the knobs stand proud of the mud in the voids; 0 = packed solid, a slick
		float PlugDepthM = 0.0f;           // depth of mud in the voids between the knobs
		float CoatM = 0.0f;                // mud over the knob tops, once the voids are full
		float HoldKPa = 0.0f;              // what holds it on: min(its adhesion to the rubber, its own strength)
		float LiquidityIndex = -1.0f;

		void Clear()
		{
			SolidCm3 = 0.0f;
			Saturation = 0.0f;
			MassKg = 0.0f;
			PlugDepthM = 0.0f;
			CoatM = 0.0f;
			HoldKPa = 0.0f;
			LiquidityIndex = -1.0f;
		}
	};

	/** What the step asks the Dirtbox to do. */
	struct FStepResult
	{
		float PickUpSolidCm3 = 0.0f;   // scoop this much off the ground at the contact, onto the tyre
		float PickUpSaturation = 0.0f;
		float FlingSolidCm3 = 0.0f;    // throw this much off the tyre as clods
		float ClodDiameterM = 0.0f;    // a void's worth of mud: what comes off when a plug lets go
		float FlingSaturation = 0.0f;
	};

	/** Where the mud sits, from its bulk volume: the voids fill first, then a coat over the knob tops. */
	inline void Geometry(const FTread& T, float BulkM3, float& OutPlugM, float& OutCoatM)
	{
		const float Area = T.TreadAreaM2();
		const float VoidVolume = T.VoidShare() * Area * T.KnobHeightM;
		OutPlugM = (BulkM3 >= VoidVolume) ? T.KnobHeightM : BulkM3 / (T.VoidShare() * Area);
		OutCoatM = std::max(BulkM3 - VoidVolume, 0.0f) / Area;
	}

	/** Bulk m3 of a given solid volume at a porosity. */
	inline float BulkM3(float SolidCm3, float Porosity)
	{
		return std::max(SolidCm3, 0.0f) * 1e-6f / (1.0f - Clamp(Porosity, 0.05f, 0.95f));
	}

	/** Fill in the derived numbers from the state. */
	inline void Derive(const FTread& T, FMudOnTyre& M)
	{
		const float Bulk = BulkM3(M.SolidCm3, M.Porosity);
		Geometry(T, Bulk, M.PlugDepthM, M.CoatM);
		const float W = WaterContent(M.Saturation, M.Porosity);
		M.LiquidityIndex = LiquidityIndex(M.Soil, W);
		M.HoldKPa = M.Soil.IsPlastic() ? std::min(AdhesionKPa(M.Soil, M.LiquidityIndex), UndrainedStrengthKPa(M.LiquidityIndex)) : 0.0f;

		// Grains at 2.65 g/cm3 and the water in their pores.
		const float SolidM3 = std::max(M.SolidCm3, 0.0f) * 1e-6f;
		M.MassKg = SolidM3 * WaterKgM3 * (GrainDensity + W * GrainDensity);

		// The plugs sit between the knobs, the coat outside them.
		const float Area = T.TreadAreaM2();
		const float PlugVolume = T.VoidShare() * Area * M.PlugDepthM;
		const float CoatVolume = Area * M.CoatM;
		const float PlugR = T.RadiusM - T.KnobHeightM + 0.5f * M.PlugDepthM;
		const float CoatR = T.RadiusM + 0.5f * M.CoatM;
		M.RadiusM = (PlugVolume + CoatVolume > 1e-12f) ? (PlugVolume * PlugR + CoatVolume * CoatR) / (PlugVolume + CoatVolume) : T.RadiusM;
		M.EffectiveKnobHeightM = std::max(T.KnobHeightM - M.PlugDepthM, 0.0f);
	}

	/**
	 * One substep. OmegaRadS is the wheel's spin; DryingCmPerSec the depth of
	 * water an open wet surface loses per second at the game's pace (the pond's
	 * evaporation rate). Updates the mud and says what to pick up and fling; the
	 * caller does both through the Dirtbox, which keeps the books.
	 */
	inline void Step(const FTread& T, const FContact& C, float OmegaRadS, float Dt, float DryingCmPerSec, FMudOnTyre& M, FStepResult& Out)
	{
		Out = FStepResult();
		const float Area = T.TreadAreaM2();
		const float Spin = std::fabs(OmegaRadS);

		// --- 1. it dries: water leaves its open surface at the potential rate ----------
		if (M.SolidCm3 > 1e-3f && DryingCmPerSec > 0.0f)
		{
			const float PoreCm3 = M.SolidCm3 * M.Porosity / (1.0f - M.Porosity);
			const float LostCm3 = DryingCmPerSec * Area * 1e4f * Dt;
			M.Saturation = std::max(M.Saturation - LostCm3 / std::max(PoreCm3, 1e-3f), 0.0f);
		}

		// --- 2. the contact presses soil into the tread; the soil parts at its weakest plane
		Derive(T, M);
		if (C.bOnGround && Spin > 0.05f && C.SinkageM > 0.0f && C.Soil.IsPlastic())
		{
			const float Wg = WaterContent(C.Saturation, C.Porosity);
			const float ILg = LiquidityIndex(C.Soil, Wg);
			const float Ag = AdhesionKPa(C.Soil, ILg);
			const float Sg = UndrainedStrengthKPa(ILg);
			// Into the empty voids, against rubber: kept where the soil is weaker
			// than its grip on the rubber, all of it once it is far weaker. Mud
			// gathering on mud once the voids are full (a tyre ballooning in heavy
			// clay) is NOT modelled: nothing measured says where fresh mud parts
			// from mud, and a guessed law snowballed to 15 kg in a check.
			const float OnRubber = (Ag > 0.0f) ? Clamp(1.0f - Sg / Ag, 0.0f, 1.0f) : 0.0f;

			// The tread that rolls through the patch this substep.
			const float Rolled = C.ContactWidthM * Spin * T.RadiusM * Dt;
			const float EmptyM = std::max(T.KnobHeightM - M.PlugDepthM, 0.0f);
			const float NewBulk = OnRubber * T.VoidShare() * std::min(EmptyM, C.SinkageM) * Rolled;
			if (NewBulk > 0.0f)
			{
				const float NewSolidCm3 = NewBulk * (1.0f - Clamp(C.Porosity, 0.05f, 0.95f)) * 1e6f;
				const float OldBulk = BulkM3(M.SolidCm3, M.Porosity);
				const float Share = NewBulk / (OldBulk + NewBulk);
				const float OldWaterCm3 = M.SolidCm3 * M.Porosity / (1.0f - M.Porosity) * M.Saturation;
				const float NewWaterCm3 = NewBulk * 1e6f * C.Porosity * Clamp(C.Saturation, 0.0f, 1.0f);
				M.Porosity = M.Porosity + (C.Porosity - M.Porosity) * Share;
				M.Soil.PlasticLimit += (C.Soil.PlasticLimit - M.Soil.PlasticLimit) * Share;
				M.Soil.LiquidLimit += (C.Soil.LiquidLimit - M.Soil.LiquidLimit) * Share;
				M.Soil.PeakAdhesionKPa += (C.Soil.PeakAdhesionKPa - M.Soil.PeakAdhesionKPa) * Share;
				M.SolidCm3 += NewSolidCm3;
				const float PoreCm3 = M.SolidCm3 * M.Porosity / (1.0f - M.Porosity);
				M.Saturation = Clamp((OldWaterCm3 + NewWaterCm3) / std::max(PoreCm3, 1e-3f), 0.0f, 1.0f);
				Out.PickUpSolidCm3 = NewSolidCm3;
				Out.PickUpSaturation = Clamp(C.Saturation, 0.0f, 1.0f);
				Derive(T, M);
			}
		}

		// --- 3. what the tread can hold against the wheel's pull ----------------------------
		if (M.SolidCm3 > 1e-3f)
		{
			const float Pull = OmegaRadS * OmegaRadS * M.RadiusM + GravityMs2;
			const float Rho = BulkDensityKgM3(M.Saturation, M.Porosity);
			const float HoldPa = M.HoldKPa * 1000.0f;
			// A coat over the knob tops is held over its own area only.
			const float CoatMax = HoldPa / (Rho * Pull);
			// A plug in a void grips the void's floor and, as deep as it goes, the
			// knob walls round it: it lets go once (1 - L) rho t pull > hold ((1 - L) + wall t).
			const float Floor = T.VoidShare();
			const float Denom = Rho * Pull * Floor - HoldPa * T.WallPerDepth();
			const float PlugMax = (Denom > 0.0f) ? std::min(HoldPa * Floor / Denom, T.KnobHeightM) : T.KnobHeightM;

			float ExcessBulk = 0.0f;
			if (M.PlugDepthM > PlugMax)
			{
				ExcessBulk += (M.PlugDepthM - PlugMax) * Floor * Area + M.CoatM * Area;   // the coat sits on the plugs
			}
			else if (M.CoatM > CoatMax)
			{
				ExcessBulk += (M.CoatM - CoatMax) * Area;
			}
			if (ExcessBulk > 0.0f)
			{
				// It goes within a turn of the wheel; standing still, within a
				// second of hanging there.
				const float Rate = Clamp(std::max(Spin * Dt / (2.0f * Pi), Dt), 0.0f, 1.0f);
				const float FlingSolidCm3 = std::min(ExcessBulk * Rate * (1.0f - Clamp(M.Porosity, 0.05f, 0.95f)) * 1e6f, M.SolidCm3);
				M.SolidCm3 -= FlingSolidCm3;
				Out.FlingSolidCm3 = FlingSolidCm3;
				Out.FlingSaturation = M.Saturation;
				// A clod is a plug: the gap between blocks across, as deep as the mud is.
				const float Gap = T.GapM();
				const float Depth = std::max(std::max(M.PlugDepthM, M.CoatM), 0.002f);
				Out.ClodDiameterM = std::cbrt(6.0f / Pi * Gap * Gap * Depth);
				if (M.SolidCm3 <= 1e-3f)
				{
					M.Clear();
				}
				Derive(T, M);
			}
		}
		else
		{
			M.Clear();
			Derive(T, M);
		}
	}
}
