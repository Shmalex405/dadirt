// BikeCommon.cpp — the bench registry and the curve helper. Engine-free.

#include "Bike/Common/BikeCommon.h"

#include <cstdio>
#include <cstring>

namespace DaBike
{
	double FCurve1D::Eval(double At) const
	{
		const size_t N = X.size();
		if (N == 0)
		{
			return 0.0;
		}
		if (N == 1 || At <= X[0])
		{
			return Y[0];
		}
		if (At >= X[N - 1])
		{
			return Y[N - 1];
		}
		size_t Hi = 1;
		while (Hi < N - 1 && X[Hi] < At)
		{
			++Hi;
		}
		const double T = (At - X[Hi - 1]) / (X[Hi] - X[Hi - 1]);
		return Y[Hi - 1] + T * (Y[Hi] - Y[Hi - 1]);
	}

	double FCurve1D::Slope(double At) const
	{
		const size_t N = X.size();
		if (N < 2)
		{
			return 0.0;
		}
		size_t Hi = 1;
		while (Hi < N - 1 && X[Hi] < At)
		{
			++Hi;
		}
		return (Y[Hi] - Y[Hi - 1]) / (X[Hi] - X[Hi - 1]);
	}

	void FBench::Printf(const char* Format, ...)
	{
		char Line[1024];
		va_list Args;
		va_start(Args, Format);
		std::vsnprintf(Line, sizeof(Line), Format, Args);
		va_end(Args);
		if (Sink)
		{
			Sink(Line, Context);
		}
	}

	void FBench::Section(const char* Title)
	{
		Printf("");
		Printf("--- %s ---", Title);
	}

	bool FBench::Check(const char* What, double Value, double Lo, double Hi, const char* Unit, const char* Source)
	{
		++Checks;
		const bool bPass = std::isfinite(Value) && Value >= Lo && Value <= Hi;
		if (!bPass)
		{
			++Failures;
		}
		Printf("  [%s] %s = %.6g %s  (expected %.6g .. %.6g; %s)",
			bPass ? "PASS" : "FAIL", What, Value, Unit, Lo, Hi, Source);
		return bPass;
	}

	std::vector<FBenchEntry>& BenchRegistry()
	{
		static std::vector<FBenchEntry> Registry;
		return Registry;
	}

	int RunBench(const char* Name, FBench::FSink Sink, void* Context)
	{
		const bool bAll = std::strcmp(Name, "all") == 0;
		int Failures = 0;
		bool bFound = false;
		for (const FBenchEntry& Entry : BenchRegistry())
		{
			if (!bAll && std::strcmp(Entry.Name, Name) != 0)
			{
				continue;
			}
			bFound = true;
			FBench Bench(Sink, Context);
			Bench.Printf("==================== bench %s: %s ====================", Entry.Name, Entry.Summary);
			Entry.Fn(Bench);
			Bench.Printf("==================== %s: %d checks, %d failed ====================",
				Entry.Name, Bench.GetChecks(), Bench.GetFailures());
			Failures += Bench.GetFailures();
		}
		return bFound ? Failures : -1;
	}
}

// The helpers themselves, so a broken interpolator cannot pass for physics.
DABIKE_BENCH(CommonSelfTest, "common", "shared helpers: curve interpolation, bisection, unit constants")
{
	B.Section("curve");
	DaBike::FCurve1D C;
	C.Add(0.0, 0.0);
	C.Add(1.0, 10.0);
	C.Add(3.0, 30.0);
	B.Check("curve mid-segment", C.Eval(2.0), 20.0 - 1e-12, 20.0 + 1e-12, "", "linear between (1,10) and (3,30)");
	B.Check("curve held below", C.Eval(-5.0), 0.0, 0.0, "", "flat beyond the first point");
	B.Check("curve held above", C.Eval(9.0), 30.0, 30.0, "", "flat beyond the last point");
	B.Check("curve slope", C.Slope(2.0), 10.0 - 1e-12, 10.0 + 1e-12, "", "segment (1,10)-(3,30)");

	B.Section("bisection");
	const double Root = DaBike::SolveBisect([](double X) { return X * X - 2.0; }, 0.0, 2.0);
	B.Check("sqrt(2) by bisection", Root, 1.41421356, 1.41421357, "", "x^2 = 2");

	B.Section("units");
	B.Check("1 psi", DaBike::KPsiToPa, 6894.75, 6894.76, "Pa", "NIST SP 811");
	B.Check("1 ft lbf", DaBike::KFtLbfToNm, 1.35581, 1.35582, "N m", "NIST SP 811");
	B.Check("1 hp", DaBike::KHpToW, 745.699, 745.700, "W", "NIST SP 811 (mechanical)");
}
