// BikeCommon.h — shared ground rules for the bike physics library.
//
// Everything under Bike/<Area>/ is plain C++20 with NO Unreal headers: the
// bike is a physics library first, and the Unreal side is a thin wrapper
// (files directly in Bike/, such as BikeBenchCommand.cpp). Parts are written
// in Source/BikeLab/Bike/ (no Unreal module there, so the game build never
// sees work in progress) and move to Source/DaDirt/Bike/ once they also
// compile under Unreal; includes are "Bike/...", so they survive the move.
// That keeps every component testable in seconds outside the editor
// (Tools/BikeBench/bench.py) and identical when it runs inside the game.
//
// Units: SI everywhere inside the library (m, kg, s, N, Pa, J, W, rad, K).
// Names carry the unit when it is not SI or could be mistaken
// (BoreM, PressurePa, TorqueNm, SpeedRadS, TempK). Convert at the edges with
// the constants below, never inline with a bare number.
//
// Numbers: no magic numbers. A value comes from the reference machine's
// manual (docs/bike/Reference250.md), a textbook or paper, or is derived from
// those; the comment beside it says which. See docs/BikeEngineering.md.

#pragma once

#include <cmath>
#include <cstdarg>
#include <vector>

namespace DaBike
{
	// ---------------------------------------------------------------------
	// Physical constants
	// ---------------------------------------------------------------------
	inline constexpr double KPi = 3.14159265358979323846;
	inline constexpr double KGravity = 9.80665;              // m/s^2, standard gravity (CGPM 1901)
	inline constexpr double KAtmPa = 101325.0;               // Pa, standard atmosphere (ISO 2533)
	inline constexpr double KStdTempK = 288.15;              // K, ISA sea level (15 C)
	inline constexpr double KAirDensity = 1.225;             // kg/m^3, ISA sea level
	inline constexpr double KAirGasConstant = 287.05;        // J/(kg K), dry air
	inline constexpr double KAirGamma = 1.4;                 // cp/cv, dry air near room temperature
	inline constexpr double KZeroCelsiusK = 273.15;          // K
	inline constexpr double KUniversalGasConstant = 8.314462618; // J/(mol K), CODATA 2018

	// ---------------------------------------------------------------------
	// Unit conversions (exact definitions where one exists)
	// ---------------------------------------------------------------------
	inline constexpr double KMmToM = 1.0e-3;
	inline constexpr double KCmToM = 1.0e-2;
	inline constexpr double KInchToM = 0.0254;               // exact
	inline constexpr double KLbfToN = 4.4482216152605;       // exact
	inline constexpr double KKgfToN = KGravity;              // exact
	inline constexpr double KPsiToPa = 6894.757293168;       // lbf/in^2
	inline constexpr double KBarToPa = 1.0e5;                // exact
	inline constexpr double KFtLbfToNm = 1.3558179483314;    // exact
	inline constexpr double KHpToW = 745.69987158227;        // mechanical horsepower
	inline constexpr double KPsToW = 735.49875;              // metric horsepower (PS, CV)
	inline constexpr double KRpmToRadS = 2.0 * KPi / 60.0;
	inline constexpr double KDegToRad = KPi / 180.0;
	inline constexpr double KCcToM3 = 1.0e-6;
	inline constexpr double KLitreToM3 = 1.0e-3;
	inline constexpr double KKmhToMs = 1.0 / 3.6;
	inline constexpr double KLbfPerInToNPerM = KLbfToN / KInchToM;
	inline constexpr double KKgfPerMmToNPerM = KKgfToN / KMmToM;

	inline double CelsiusToK(double C) { return C + KZeroCelsiusK; }

	// ---------------------------------------------------------------------
	// Small numeric helpers, shared so every component does them the same way
	// ---------------------------------------------------------------------

	/** A curve given as points (x ascending), read by linear interpolation and
	 *  held flat beyond the ends. For published data (a dyno curve, a leverage
	 *  curve read off a chart), never as a substitute for a physical model. */
	struct FCurve1D
	{
		std::vector<double> X;
		std::vector<double> Y;

		void Add(double InX, double InY) { X.push_back(InX); Y.push_back(InY); }
		bool IsEmpty() const { return X.empty(); }
		double Eval(double At) const;
		/** Slope dY/dX at At, from the segment At falls in. */
		double Slope(double At) const;
	};

	/** Root of F on [Lo, Hi] by bisection (F(Lo) and F(Hi) must differ in sign).
	 *  Deterministic and safe, which matters more here than speed. */
	template <typename TFunc>
	double SolveBisect(TFunc&& F, double Lo, double Hi, double Tolerance = 1.0e-10, int MaxIterations = 200)
	{
		double FLo = F(Lo);
		for (int It = 0; It < MaxIterations && (Hi - Lo) > Tolerance; ++It)
		{
			const double Mid = 0.5 * (Lo + Hi);
			const double FMid = F(Mid);
			if ((FMid < 0.0) == (FLo < 0.0))
			{
				Lo = Mid;
				FLo = FMid;
			}
			else
			{
				Hi = Mid;
			}
		}
		return 0.5 * (Lo + Hi);
	}

	inline double Clamp(double V, double Lo, double Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); }
	inline double Square(double V) { return V * V; }

	// ---------------------------------------------------------------------
	// Benches: the component's dyno, run outside Unreal by Tools/BikeBench
	// and inside the game by the DaDirt.Bench console command
	// ---------------------------------------------------------------------

	/** What a bench writes to. Print for tables; Check for a number that must
	 *  land in a range a source gives, which is what makes a bench a test. */
	class FBench
	{
	public:
		using FSink = void (*)(const char* Line, void* Context);

		FBench(FSink InSink, void* InContext) : Sink(InSink), Context(InContext) {}

		/** printf-style; one call is one line (no trailing newline needed). */
		void Printf(const char* Format, ...);
		void Section(const char* Title);

		/** Value must fall in [Lo, Hi]. Source says where the range comes from
		 *  (a manual page, a paper, a derivation). Returns true on pass. */
		bool Check(const char* What, double Value, double Lo, double Hi, const char* Unit, const char* Source);

		int GetChecks() const { return Checks; }
		int GetFailures() const { return Failures; }

	private:
		FSink Sink = nullptr;
		void* Context = nullptr;
		int Checks = 0;
		int Failures = 0;
	};

	using FBenchFn = void (*)(FBench& Bench);

	struct FBenchEntry
	{
		const char* Name = nullptr;     // what you type: bench.py fork, DaDirt.Bench fork
		const char* Summary = nullptr;
		FBenchFn Fn = nullptr;
	};

	/** Every registered bench, in registration order. */
	std::vector<FBenchEntry>& BenchRegistry();

	struct FBenchRegistrar
	{
		FBenchRegistrar(const char* Name, const char* Summary, FBenchFn Fn)
		{
			BenchRegistry().push_back(FBenchEntry{ Name, Summary, Fn });
		}
	};

	/** Runs the bench called Name (or every bench for "all"); returns failures, or -1 if no such bench. */
	int RunBench(const char* Name, FBench::FSink Sink, void* Context);
}

// Define a bench in a component's .cpp:
//   DABIKE_BENCH(ForkSpring, "forkspring", "fork spring force vs travel, both legs")
//   { B.Section("..."); B.Printf(...); B.Check(...); }
// Id must be unique across the whole library (unity builds put files together).
#define DABIKE_BENCH(Id, Name, Summary) \
	static void DaBikeBench_##Id(DaBike::FBench& B); \
	static DaBike::FBenchRegistrar DaBikeBenchRegistrar_##Id(Name, Summary, &DaBikeBench_##Id); \
	static void DaBikeBench_##Id(DaBike::FBench& B)
