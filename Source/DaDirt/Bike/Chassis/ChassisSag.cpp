// ChassisSag.cpp — the sag equilibrium and the "sag" bench: does the spring,
// the linkage and the masses agree with what mechanics measure?

#include "Bike/Chassis/ChassisSag.h"
#include "Bike/Chassis/ChassisBenchRef.h"

#include <cmath>

namespace DaBike::Chassis
{
	namespace SagDetail
	{
		struct FEval
		{
			FGroundPose Pose;
			double MassKg = 0.0;
			FVec2 CoGFrame;
			FVec2 CoGGround;
			double FrontLoadN = 0.0;
			double RearLoadN = 0.0;
		};

		inline bool IsFrontUnsprung(EMassBody B) { return B == EMassBody::ForkLower || B == EMassBody::FrontWheel; }
		inline bool IsRearUnsprung(EMassBody B)
		{
			return B == EMassBody::Swingarm || B == EMassBody::RearWheel || B == EMassBody::RelayArm || B == EMassBody::ConnectingRod;
		}

		inline FEval Evaluate(const FChassis& C, const std::vector<FMassItem>& Parts, const FRiderPose* Rider, double Fork, double Rear)
		{
			FEval E;
			E.Pose = PlaceOnGround(C, Fork, Rear);
			FVec2 Moment;
			for (const FMassItem& I : Parts)
			{
				E.MassKg += I.MassKg;
				Moment = Moment + ItemPositionAt(C, I, Fork, Rear) * I.MassKg;
			}
			if (Rider)
			{
				E.MassKg += Rider->MassKg;
				Moment = Moment + Rider->CoG * Rider->MassKg;
			}
			E.CoGFrame = Moment * (1.0 / E.MassKg);
			E.CoGGround = FrameToGround(E.Pose, E.CoGFrame);
			// Moment balance about the rear contact patch
			const double W = E.MassKg * KGravity;
			E.FrontLoadN = W * (E.CoGGround.X - E.Pose.RearContactX) / E.Pose.WheelbaseM;
			E.RearLoadN = W - E.FrontLoadN;
			return E;
		}

		/** Net generalised force along the fork's travel (positive: the fork wants to compress further). */
		inline double FrontResidual(const FChassis& C, const std::vector<FMassItem>& Parts, const FRiderPose* Rider,
			const FForceOfTravel& Fork, double ForkTravel, double RearTravel)
		{
			const FEval E = Evaluate(C, Parts, Rider, ForkTravel, RearTravel);
			const double AlongUp = C.SteeringAxisDir.Dot(E.Pose.GroundUp);   // cos(rake)
			double Unsprung = 0.0;
			for (const FMassItem& I : Parts)
			{
				if (IsFrontUnsprung(I.Body))
				{
					Unsprung += I.MassKg;
				}
			}
			return (E.FrontLoadN - Unsprung * KGravity) * AlongUp - Fork(ForkTravel);
		}

		/** Net generalised force in rear wheel travel (positive: the rear wants to compress further). */
		inline double RearResidual(const FChassis& C, const std::vector<FMassItem>& Parts, const FRiderPose* Rider,
			const FForceOfTravel& Shock, double ForkTravel, double RearTravel)
		{
			const FEval E = Evaluate(C, Parts, Rider, ForkTravel, RearTravel);
			const FVec2 Up = E.Pose.GroundUp;
			const double H = 1.0e-6;
			const FVec2 DAxle = (RearAxleAt(C, RearTravel + H) - RearAxleAt(C, RearTravel - H)) * (0.5 / H);
			double GravityWork = 0.0;
			for (const FMassItem& I : Parts)
			{
				if (IsRearUnsprung(I.Body))
				{
					const FVec2 D = (ItemPositionAt(C, I, ForkTravel, RearTravel + H) - ItemPositionAt(C, I, ForkTravel, RearTravel - H)) * (0.5 / H);
					GravityWork += I.MassKg * KGravity * D.Dot(Up);
				}
			}
			const FRearState St = SolveRearAtWheelTravel(C.Rear, RearTravel);
			const double ShockWork = St.LeverageRatio > 0.0 ? Shock(St.ShockStrokeM) / St.LeverageRatio : 0.0;
			return E.RearLoadN * DAxle.Dot(Up) - GravityWork - ShockWork;
		}

		/** Root in [0, Max] of a decreasing residual; clamps at the ends. */
		template <typename TFunc>
		double RootOnTravel(TFunc&& F, double Max)
		{
			if (F(0.0) <= 0.0)
			{
				return 0.0;
			}
			if (F(Max) >= 0.0)
			{
				return Max;
			}
			return SolveBisect(F, 0.0, Max, 1.0e-12);
		}
	}

	FSagResult SolveSag(const FChassis& C, const std::vector<FMassItem>& Parts, const FRiderPose* Rider,
		const FForceOfTravel& ShockForceOfStroke, const FForceOfTravel& ForkForceOfTravel)
	{
		using namespace SagDetail;
		FSagResult R;
		double Fork = 0.03;
		double Rear = 0.04;
		const double ForkMax = C.Spec.Front.ForkTravelM;
		const double RearMax = C.Spec.Swingarm.RearWheelTravelM;
		// Gauss-Seidel: the front and rear are each solved exactly with the other
		// held; the load split couples them only weakly (through the pitch).
		for (int It = 1; It <= 200; ++It)
		{
			const double ForkNew = RootOnTravel([&](double F) { return FrontResidual(C, Parts, Rider, ForkForceOfTravel, F, Rear); }, ForkMax);
			const double RearNew = RootOnTravel([&](double W) { return RearResidual(C, Parts, Rider, ShockForceOfStroke, ForkNew, W); }, RearMax);
			const double Change = std::fabs(ForkNew - Fork) + std::fabs(RearNew - Rear);
			Fork = ForkNew;
			Rear = RearNew;
			R.Iterations = It;
			if (Change < 1.0e-10)
			{
				R.bConverged = true;
				break;
			}
		}
		const FEval E = Evaluate(C, Parts, Rider, Fork, Rear);
		const FRearState St = SolveRearAtWheelTravel(C.Rear, Rear);
		R.ForkTravelM = Fork;
		R.RearWheelTravelM = Rear;
		R.ShockStrokeM = St.ShockStrokeM;
		R.LeverageRatio = St.LeverageRatio;
		R.FrontLoadN = E.FrontLoadN;
		R.RearLoadN = E.RearLoadN;
		R.ForkForceN = ForkForceOfTravel(Fork);
		R.ShockForceN = ShockForceOfStroke(St.ShockStrokeM);
		R.TotalMassKg = E.MassKg;
		R.CoGGround = E.CoGGround;
		R.Pose = E.Pose;
		return R;
	}
}

// ---------------------------------------------------------------------------
// Bench
// ---------------------------------------------------------------------------

namespace DaBike::Chassis::SagBench
{
	inline double Mm(double M) { return M / KMmToM; }

	inline FForceOfTravel Shock(double RateNPerM, double PreloadM)
	{
		return [RateNPerM, PreloadM](double S) { return BenchRef::CoilForceN(RateNPerM, PreloadM, S); };
	}
	inline FForceOfTravel Fork()
	{
		return [](double S) { return BenchRef::ForkLegs * BenchRef::CoilForceN(BenchRef::ForkSpringRatePerLegNPerM, BenchRef::ForkPreloadM, S); };
	}

	inline void Print(FBench& B, const char* What, const FSagResult& R)
	{
		B.Printf("  %-34s rear %6.1f mm (shock %5.1f, LR %.3f)  fork %5.1f mm   loads F %6.0f / R %6.0f N (%.1f %% front)  CoG %4.0f mm high  [%d it%s]",
			What, Mm(R.RearWheelTravelM), Mm(R.ShockStrokeM), R.LeverageRatio, Mm(R.ForkTravelM), R.FrontLoadN, R.RearLoadN,
			100.0 * R.FrontLoadN / (R.FrontLoadN + R.RearLoadN), Mm(R.CoGGround.Z), R.Iterations, R.bConverged ? "" : ", NOT converged");
	}
}

DABIKE_BENCH(ChassisSag, "sag", "static and race sag from masses, linkage and the manual's springs, against the 2027 manual")
{
	using namespace DaBike;
	using namespace DaBike::Chassis;
	using namespace DaBike::Chassis::SagBench;

	const FChassisSpec Spec;
	const FChassis C = BuildChassis(Spec);
	const FBikeMassSpec MS;
	const std::vector<FMassItem> Parts = ReferenceBikeParts(C, MS);
	const FRiderSpec RiderSpec;
	const FRiderPose Rider = PoseRider(C, RiderSpec, ERiderPosture::Seated);
	const double K = BenchRef::ShockSpringRateNPerM;
	const double P7 = BenchRef::ShockPreloadStockM;

	auto RaceSagAt = [&](const FChassis& Cx, double RateNPerM, double PreloadM, double RiderKg)
	{
		FRiderSpec Rs = RiderSpec;
		Rs.MassKg = RiderKg;
		const FRiderPose Rp = PoseRider(Cx, Rs, ERiderPosture::Seated);
		return SolveSag(Cx, ReferenceBikeParts(Cx, MS), &Rp, Shock(RateNPerM, PreloadM), Fork());
	};
	auto PreloadFor = [&](const FChassis& Cx, double SagM, double RiderKg)
	{
		return SolveBisect([&](double Pl) { return SagM - RaceSagAt(Cx, K, Pl, RiderKg).RearWheelTravelM; }, -0.015, 0.035, 1.0e-9);
	};

	B.Section("the manual's settings: shock 54 N/mm with 7.0 mm preload (378 N), fork 2 x 4.7 N/mm (preload 5 mm assumed); 80 kg rider in gear, seated");
	const FSagResult Static = SolveSag(C, Parts, nullptr, Shock(K, P7), Fork());
	const FSagResult Race = SolveSag(C, Parts, &Rider, Shock(K, P7), Fork());
	Print(B, "static sag (bike alone, full tank)", Static);
	Print(B, "race sag (80 kg rider)", Race);
	B.Printf("  virtual work at race sag: shock %.0f N / LR %.3f = %.0f N at the axle, against %.0f N rear load less the rear unsprung parts' share",
		Race.ShockForceN, Race.LeverageRatio, Race.ShockForceN / Race.LeverageRatio, Race.RearLoadN);
	B.Printf("  Yamaha's window is 90-100 mm [manual, OSM 2027 p. 10-3]: this rider sits %.1f mm %s it",
		Race.RearWheelTravelM < BenchRef::RaceSagYamahaLoM ? Mm(BenchRef::RaceSagYamahaLoM - Race.RearWheelTravelM) : (Race.RearWheelTravelM > BenchRef::RaceSagYamahaHiM ? Mm(Race.RearWheelTravelM - BenchRef::RaceSagYamahaHiM) : 0.0),
		Race.RearWheelTravelM < BenchRef::RaceSagYamahaLoM ? "below" : (Race.RearWheelTravelM > BenchRef::RaceSagYamahaHiM ? "above" : "inside"));
	B.Check("converged", (Static.bConverged && Race.bConverged) ? 1.0 : 0.0, 1.0, 1.0, "", "equilibrium solve");
	B.Check("geometry pose = computed static sag, rear", Mm(Static.RearWheelTravelM - Spec.GeometryPoseRearTravelM), -1.0, 1.0, "mm",
		"FChassisSpec::GeometryPoseRearTravelM must match (the published geometry is read at static sag)");
	B.Check("geometry pose = computed static sag, fork", Mm(Static.ForkTravelM - Spec.GeometryPoseForkTravelM), -1.0, 1.0, "mm",
		"FChassisSpec::GeometryPoseForkTravelM must match");
	B.Check("static sag at the manual's preload", Mm(Static.RearWheelTravelM), Mm(BenchRef::StaticSagLoM), Mm(BenchRef::StaticSagHiM), "mm",
		"[typical, confirm] tuners' 25-40 mm; KTM manual 35 mm");

	B.Section("Yamaha's procedure: set the sag with the preload ring (1.5 mm a turn); can this rider reach the window?");
	const double PLo = PreloadFor(C, BenchRef::RaceSagYamahaHiM, RiderSpec.MassKg);   // more sag needs less preload
	const double PHi = PreloadFor(C, BenchRef::RaceSagYamahaLoM, RiderSpec.MassKg);
	const double PerTurn = Mm(RaceSagAt(C, K, P7, RiderSpec.MassKg).RearWheelTravelM - RaceSagAt(C, K, P7 + BenchRef::ShockPreloadPerTurnM, RiderSpec.MassKg).RearWheelTravelM);
	B.Printf("  100 mm needs %.1f mm preload, 90 mm needs %.1f mm (standard 7.0); one turn of the ring moves the sag %.1f mm", Mm(PLo), Mm(PHi), PerTurn);
	B.Check("preload for 100 mm race sag, inside the adjuster", Mm(PLo), Mm(BenchRef::ShockPreloadMinM), Mm(BenchRef::ShockPreloadMaxM), "mm", "[manual, OSM 2027 p. 3-32] 1.5-18.0 mm");
	B.Check("preload for 90 mm race sag, inside the adjuster", Mm(PHi), Mm(BenchRef::ShockPreloadMinM), Mm(BenchRef::ShockPreloadMaxM), "mm", "[manual, OSM 2027 p. 3-32] 1.5-18.0 mm");

	B.Section("race sag against rider mass at the manual's settings");
	for (double M = 60.0; M <= 100.0 + 1e-9; M += 5.0)
	{
		const FSagResult R = RaceSagAt(C, K, P7, M);
		B.Printf("  rider %3.0f kg in gear: race sag %5.1f mm, fork %5.1f mm, pitch %+.2f deg (nose up), rake %.2f deg, trail %.1f mm",
			M, Mm(R.RearWheelTravelM), Mm(R.ForkTravelM), -R.Pose.PitchRad / KDegToRad, R.Pose.RakeRad / KDegToRad, Mm(R.Pose.TrailM));
	}
	const double MLo = SolveBisect([&](double M) { return RaceSagAt(C, K, P7, M).RearWheelTravelM - BenchRef::RaceSagYamahaLoM; }, 40.0, 140.0, 1.0e-4);
	const double MHi = SolveBisect([&](double M) { return RaceSagAt(C, K, P7, M).RearWheelTravelM - BenchRef::RaceSagYamahaHiM; }, 40.0, 140.0, 1.0e-4);
	B.Printf("  at the standard 7.0 mm preload the 90-100 mm window fits riders of %.1f-%.1f kg in gear", MLo, MHi);

	B.Section("the shock stroke is a placeholder (137 mm, Ohlins); what each candidate does to the 80 kg rider at 7.0 mm");
	for (double St : { 0.130, 0.132, 0.135, 0.137, 0.140 })
	{
		FChassisSpec Sx = Spec;
		Sx.Linkage.ShockStrokeM = St;
		const FChassis Cx = BuildChassis(Sx);
		const FSagResult R = RaceSagAt(Cx, K, P7, RiderSpec.MassKg);
		B.Printf("  stroke %5.1f mm: top mount (%6.1f, %6.1f) mm, LR top %.3f / sag %.3f / bottom %.3f, race sag %5.1f mm, static %5.1f mm",
			Mm(St), Mm(Cx.Rear.T.X), Mm(Cx.Rear.T.Z), SolveRearAtRotation(Cx.Rear, 0.0).LeverageRatio, R.LeverageRatio,
			SolveRearAtWheelTravel(Cx.Rear, Sx.Swingarm.RearWheelTravelM).LeverageRatio, Mm(R.RearWheelTravelM),
			Mm(SolveSag(Cx, ReferenceBikeParts(Cx, MS), nullptr, Shock(K, P7), Fork()).RearWheelTravelM));
	}

	B.Section("testers' 2027 baselines (not stock): KF 103 mm, CN-R 105 mm");
	B.Printf("  preload this 80 kg rider would need for 103 mm: %.1f mm (adjuster minimum 1.5)", Mm(PreloadFor(C, 0.103, RiderSpec.MassKg)));

	B.Section("cross-check, 2025-26 bike: same relay arm and rod, 312 mm travel, Ohlins 460/137 shock, JBI's chart (printed, not checked: the 2025-26 frame differs)");
	{
		FChassisSpec S26 = Spec;
		S26.Swingarm.RearWheelTravelM = 0.312;
		S26.Linkage.ShockLengthExtendedM = 0.460;
		const FChassis C26 = BuildChassis(S26);
		B.Printf("  race sag at 8 mm preload (JBI 6-10), 80 kg rider: %.1f mm (JBI: 101-106 mm)", Mm(RaceSagAt(C26, K, 0.008, RiderSpec.MassKg).RearWheelTravelM));
		B.Printf("    rider lb (JBI band)   in gear kg   rate for 104 mm at 8 mm preload   JBI rate N/mm");
		struct FBand { double LbLo, LbHi, JbiRate; };
		const FBand Bands[] = { { 120, 135, 50 }, { 155, 170, 54 }, { 200, 215, 58 } };
		const double GearKg = 7.0;   // helmet, boots, armour, kit [typical, confirm]
		const double LbToKg = 0.45359237;
		for (const FBand& Bd : Bands)
		{
			const double Kg = 0.5 * (Bd.LbLo + Bd.LbHi) * LbToKg + GearKg;
			const double Rate = SolveBisect([&](double Kr) { return RaceSagAt(C26, Kr, 0.008, Kg).RearWheelTravelM - 0.104; }, 30.0e3, 90.0e3, 1.0e-3);
			B.Printf("    %3.0f-%3.0f               %6.1f       %6.1f                            %4.0f", Bd.LbLo, Bd.LbHi, Kg, Rate / BenchRef::KNPerMmToNPerM, Bd.JbiRate);
		}
	}
}
