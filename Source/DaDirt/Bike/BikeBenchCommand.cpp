// BikeBenchCommand.cpp — the Unreal glue for the bike library's benches.
//
// DaDirt.Bench <name ...> runs the same component dyno sheets that
// Tools/BikeBench/bench.py runs outside the editor, and prints them to the
// log (category LogBike), so a -DirtScript run can quote them. The library
// itself (Bike/<Area>/) has no Unreal headers; this file is the only bridge.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

#include "Bike/Common/BikeCommon.h"

DEFINE_LOG_CATEGORY_STATIC(LogBike, Log, All);

namespace DaBikeUnreal
{
	static void BenchLine(const char* Line, void* /*Context*/)
	{
		UE_LOG(LogBike, Log, TEXT("%s"), UTF8_TO_TCHAR(Line));
	}

	static void RunBenchCommand(const TArray<FString>& Args)
	{
		if (Args.Num() == 0 || Args[0] == TEXT("list"))
		{
			UE_LOG(LogBike, Log, TEXT("Bike benches (DaDirt.Bench <name ...> | all):"));
			for (const DaBike::FBenchEntry& Entry : DaBike::BenchRegistry())
			{
				UE_LOG(LogBike, Log, TEXT("  %-20s %s"), UTF8_TO_TCHAR(Entry.Name), UTF8_TO_TCHAR(Entry.Summary));
			}
			return;
		}
		for (const FString& Name : Args)
		{
			const int32 Failures = DaBike::RunBench(TCHAR_TO_UTF8(*Name), &BenchLine, nullptr);
			if (Failures < 0)
			{
				UE_LOG(LogBike, Warning, TEXT("No bench called '%s' (DaDirt.Bench list shows them)"), *Name);
			}
			else
			{
				UE_LOG(LogBike, Log, TEXT("DaDirt.Bench %s: %d failed checks"), *Name, Failures);
			}
		}
	}
}

static FAutoConsoleCommand GDaBikeBenchCmd(
	TEXT("DaDirt.Bench"),
	TEXT("Run bike component benches (each part's dyno sheet, checked against the real bike): DaDirt.Bench <name ...> | list | all"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&DaBikeUnreal::RunBenchCommand));
