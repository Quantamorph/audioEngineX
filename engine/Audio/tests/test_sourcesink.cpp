// M2.5 tests - AudioSource/AudioSink helpers. Returns non-zero on failure.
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

void TestSilenceSource() {
	SilenceSource src;
	AudioBufferF buf(2, 4);
	for (std::size_t c = 0; c < 2; ++c)
		for (std::size_t i = 0; i < 4; ++i)
			buf(c, i) = 0.7f;

	const std::size_t n = src.Render(buf);
	Check(n == 4, "silence produces full frame count");
	Check(buf(0, 0) == 0.0f && buf(1, 3) == 0.0f, "silence clears buffer");
}

void TestPeakMeter() {
	PeakMeter meter;
	AudioBufferF buf(2, 4);
	// ch0: peak 0.5, ch1: peak 0.25 (with a negative value).
	buf(0, 0) = 0.5f; buf(0, 1) = -0.1f; buf(0, 2) = 0.2f; buf(0, 3) = 0.0f;
	buf(1, 0) = -0.25f; buf(1, 1) = 0.1f; buf(1, 2) = 0.0f; buf(1, 3) = 0.05f;

	meter.Push(buf);
	Check(meter.NumChannels() == 2, "meter channel count");
	Check(meter.Peak(0) == 0.5f, "ch0 peak");
	Check(meter.Peak(1) == 0.25f, "ch1 peak (abs of negative)");

	// Out-of-range channel query is safe.
	Check(meter.Peak(9) == 0.0f, "out-of-range peak is zero");
}

void TestSourceThroughChain() {
	// A non-silent custom source feeding a chain via the device-style pump.
	struct RampSource final : AudioSource {
		Sample base;
		explicit RampSource(Sample b) : base(b) {}
		std::size_t Render(AudioBufferF& buffer) noexcept override {
			const std::size_t frames = buffer.NumFrames();
			for (std::size_t c = 0; c < buffer.NumChannels(); ++c) {
				Sample* ch = buffer.GetChannel(c);
				for (std::size_t i = 0; i < frames; ++i)
					ch[i] = base + static_cast<Sample>(i);
			}
			return frames;
		}
	} ramp{1.0f};

	AudioBufferF buf(1, 3);
	const std::size_t n = ramp.Render(buf);
	Check(n == 3, "ramp produced frames");
	Check(buf(0, 0) == 1.0f && buf(0, 2) == 3.0f, "ramp values");

	PeakMeter meter;
	meter.Push(buf);
	Check(meter.Peak(0) == 3.0f, "meter sees ramp peak");
}

} // namespace

int main() {
	TestSilenceSource();
	TestPeakMeter();
	TestSourceThroughChain();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M2.5 source/sink tests passed\n");
	return 0;
}