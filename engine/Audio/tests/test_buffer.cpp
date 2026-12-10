// M2.1 tests - AudioBuffer. Returns non-zero on failure.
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

void TestConstruction() {
	ae::AudioBufferF buf;
	Check(buf.Empty(), "default buffer empty");

	buf.SetSize(2, 4);
	Check(buf.NumChannels() == 2, "channels");
	Check(buf.NumFrames() == 4, "frames");
	Check(!buf.Empty(), "not empty after setsize");

	// Zero-initialized.
	bool allZero = true;
	for (std::size_t c = 0; c < buf.NumChannels(); ++c)
		for (std::size_t i = 0; i < buf.NumFrames(); ++i)
			if (buf(c, i) != Sample(0)) allZero = false;
	Check(allZero, "buffer zero-initialized");
}

void TestChannelAccess() {
	ae::AudioBufferF buf(2, 3);
	Sample* ch0 = buf.GetChannel(0);
	Sample* ch1 = buf.GetChannel(1);
	ch0[0] = 1.0f; ch0[1] = 2.0f; ch0[2] = 3.0f;
	ch1[0] = 4.0f; ch1[1] = 5.0f; ch1[2] = 6.0f;

	Check(buf(0, 0) == 1.0f, "ch0 f0");
	Check(buf(1, 2) == 6.0f, "ch1 f2");

	// Planar: channels are independent spans.
	Check(buf.GetChannel(0) + 3 == buf.GetChannel(1), "planar layout");
}

void TestClearAndGain() {
	ae::AudioBufferF buf(1, 4);
	for (std::size_t i = 0; i < 4; ++i)
		buf(0, i) = 0.5f;

	buf.ApplyGain(2.0f);
	Check(buf(0, 0) == 1.0f, "apply gain");

	buf.ClearChannel(0);
	Check(buf(0, 0) == 0.0f, "clear channel");

	buf(0, 0) = 1.0f;
	buf.Clear();
	Check(buf(0, 0) == 0.0f, "clear all");
}

void TestCopyAndAdd() {
	ae::AudioBufferF src(2, 4);
	ae::AudioBufferF dst(2, 4);
	for (std::size_t c = 0; c < 2; ++c)
		for (std::size_t i = 0; i < 4; ++i)
			src(c, i) = static_cast<Sample>(c + i + 1);

	dst.CopyFrom(src, 4);
	Check(dst(0, 0) == 1.0f && dst(1, 3) == 5.0f, "copy from");

	ae::AudioBufferF twice = dst;
	twice.AddFrom(dst, 4);
	Check(twice(0, 0) == 2.0f, "add from doubles");
	Check(twice(1, 2) == 8.0f, "add from ch1");
}

} // namespace

int main() {
	TestConstruction();
	TestChannelAccess();
	TestClearAndGain();
	TestCopyAndAdd();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M2.1 buffer tests passed\n");
	return 0;
}