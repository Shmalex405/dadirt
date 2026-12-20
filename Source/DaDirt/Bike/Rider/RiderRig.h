// RiderRig.h — a stand-in bike for the rider's benches: one rigid body with
// the YZ250F's touch points, held still, shaken, or thrown, with the rider on
// it in the same multibody. When the real bike exists, it replaces this body.

#pragma once

#include "Bike/Rider/RiderSystem.h"

namespace DaBike::Rider
{
	/** The whole 2027 YZ250F frozen rigid, frame-body coords, topped out: the Chassis
	 *  area's ComputeBikeMass on ReferenceBikeParts (107 kg wet [manual], CoG and pitch
	 *  inertia [derived, Chassis]). Roll and yaw inertia are not computed there yet. */
	struct FRigBikeSpec
	{
		double MassKg = 107.0;
		FVec3 Com{ 0.153548, 0.0, 0.139982 };   // 660 mm above the ground
		FVec3 Inertia{ 7.0, 25.107, 18.0 };      // roll [typical, confirm], pitch [derived, Chassis], yaw [typical, confirm]
	};

	enum class ERigMotion : uint8_t { Held, Heave, Free };

	class FRiderRig : public IMultibodyForces
	{
	public:
		FRiderSystem Rider;
		FRigBikeSpec BikeSpec;
		FMultibody MB;
		FMultibodyState S;
		FMultibodyScratch Kin;
		FRK4Work Work;
		FVec3 Gravity{ 0, 0, -9.80665 };
		double Dt = 1.0 / 960.0;
		double Time = 0.0;

		ERigMotion Motion = ERigMotion::Held;
		double HeaveAmpM = 0.0;                // Heave: z = A sin(2 pi f t)
		double HeaveHz = 0.0;
		FVec3 BasePos;                         // frame-body origin when level on the ground

		explicit FRiderRig(ERigMotion InMotion, const FRiderSpec& Spec = FRiderSpec());

		void Place(const FRiderIntent& Intent);
		void Step(const FPadState& Pad);

		/** Front and rear axle loads (N) from moment balance about the rear contact patch,
		 *  using the bike's weight and the rider's last-substep forces on the bike. */
		void AxleLoads(double& Front, double& Rear) const;

		void PrepareStage(double T, FMultibodyState& Stage) override;
		void Forces(double T, double Weight, const FMultibodyState& Stage, const FMultibodyScratch& StageKin,
			std::vector<double>& Tau, std::vector<FSVec>& Fext) override;
	};

	/** A pad that asks for Intent's posture (stand state comes from the latch). */
	FPadState PadFor(const FRiderIntent& Intent);
}
