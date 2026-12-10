// M1.5 tests - logging. Returns non-zero on failure.
#include <ae/core/Core.h>

#include <cstdio>

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestLevelFilter() {
	ae::Log::SetLevel(ae::LogLevel::Warn);
	Check(ae::Log::Level() == ae::LogLevel::Warn, "level set/get");

	// Info below Warn should be filtered (no crash; sink not invoked).
	ae::Log::Info("this should be filtered");

	ae::Log::SetLevel(ae::LogLevel::Trace);
	Check(ae::Log::Level() == ae::LogLevel::Trace, "level reset to trace");
}

void TestRingSink() {
	ae::RingLogSink ring;
	ae::Log::ClearSinks();
	ae::Log::AddSink(&ring);
	ae::Log::SetLevel(ae::LogLevel::Trace);

	ae::Log::Write(ae::LogLevel::Info, "hello ring");
	ae::Log::WriteRT("rt line");

	auto lines = ring.ReadAll();
	Check(lines.size() == 2, "ring captured 2 lines");
	if (lines.size() == 2) {
		Check(lines[0] == ae::String("hello ring"), "ring line 0 content");
		Check(lines[1] == ae::String("rt line"), "ring line 1 content");
	}

	// After drain, ring is empty.
	auto empty = ring.ReadAll();
	Check(empty.empty(), "ring drained empty");
}

void TestRingTruncation() {
	ae::RingLogSink ring;
	ae::Log::ClearSinks();
	ae::Log::AddSink(&ring);
	ae::Log::SetLevel(ae::LogLevel::Trace);

	// Message longer than kMsgSize-1 gets truncated (no overflow).
	ae::String big;
	for (int i = 0; i < 500; ++i)
		big.Append("x");
	ae::Log::Write(ae::LogLevel::Error, big.Std());

	auto lines = ring.ReadAll();
	Check(lines.size() == 1, "truncation: one line");
	if (lines.size() == 1)
		Check(lines[0].Size() == ae::RingLogSink::kMsgSize - 1,
			  "truncation: capped at kMsgSize-1");
}

} // namespace

int main() {
	TestLevelFilter();
	TestRingSink();
	TestRingTruncation();

	// Restore a sane default for any later tests in the process.
	ae::Log::SetLevel(ae::LogLevel::Info);

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M1.5 tests passed\n");
	return 0;
}