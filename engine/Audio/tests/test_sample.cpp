// M2.1 tests - sample formats + conversions. Returns non-zero on failure.
#include <ae/audio/Audio.h>

#include <cstdio>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestClamp() {
	Check(ae::ClampSample(0.5f) == 0.5f, "clamp in range");
	Check(ae::ClampSample(2.0f) == 1.0f, "clamp high");
	Check(ae::ClampSample(-2.0f) == -1.0f, "clamp low");
}

void TestInt16RoundTrip() {
	const Sample in = 0.5f;
	const ae::i16 pcm = ae::SampleToInt16(in);
	Check(pcm == 16384, "int16 scale");
	const Sample back = ae::Int16ToSample(pcm);
	Check(back > 0.4f && back < 0.6f, "int16 roundtrip approx");

	Check(ae::SampleToInt16(1.0f) == 32767, "int16 max");
	Check(ae::SampleToInt16(-1.0f) == -32767, "int16 min");
}

void TestInt24() {
	const ae::i32 pcm = ae::SampleToInt24(1.0f);
	Check(pcm == 8388607, "int24 max");
	const Sample back = ae::Int24ToSample(pcm);
	Check(back > 0.99f, "int24 roundtrip");
}

void TestInt32() {
	const ae::i32 pcm = ae::SampleToInt32(1.0f);
	Check(pcm == 2147483647, "int32 max");
	const Sample back = ae::Int32ToSample(pcm);
	Check(back > 0.99f, "int32 roundtrip");
}

void TestClampingOnConvert() {
	// Out-of-range float clamps rather than wrapping.
	Check(ae::SampleToInt16(5.0f) == 32767, "int16 clamps high");
	Check(ae::SampleToInt16(-5.0f) == -32767, "int16 clamps low");
}

} // namespace

int main() {
	TestClamp();
	TestInt16RoundTrip();
	TestInt24();
	TestInt32();
	TestClampingOnConvert();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M2.1 sample tests passed\n");
	return 0;
}