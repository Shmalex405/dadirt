// The standalone bench runner: every component's dyno, outside Unreal.
// Built and run by Tools/BikeBench/bench.py; see that file.

#include "Bike/Common/BikeCommon.h"

#include <cstdio>
#include <cstring>

static void BikeBenchPrintLine(const char* Line, void* /*Context*/)
{
	std::printf("%s\n", Line);
}

int main(int Argc, char** Argv)
{
	if (Argc < 2 || std::strcmp(Argv[1], "list") == 0)
	{
		std::printf("benches:\n");
		for (const DaBike::FBenchEntry& Entry : DaBike::BenchRegistry())
		{
			std::printf("  %-20s %s\n", Entry.Name, Entry.Summary);
		}
		return 0;
	}
	int Failures = 0;
	for (int I = 1; I < Argc; ++I)
	{
		const int Result = DaBike::RunBench(Argv[I], &BikeBenchPrintLine, nullptr);
		if (Result < 0)
		{
			std::printf("no bench called '%s' (bench.py list shows them)\n", Argv[I]);
			return 2;
		}
		Failures += Result;
	}
	std::printf("\nTOTAL FAILED CHECKS: %d\n", Failures);
	return Failures == 0 ? 0 : 1;
}
