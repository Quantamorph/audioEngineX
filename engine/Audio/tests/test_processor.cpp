// M2.2 tests - IAudioProcessor contract + ProcessSpec. Returns non-zero on failure.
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

// Minimal concrete processor: applies a fixed gain. Demonstrates the
// Prepare/Process/Reset lifecycle with no allocation in Process().
class GainProcessor final : public IAudioProcessor {
public:
	explicit GainProcessor(Sample g) : gain_(g) {}

	void Prepare(const ProcessSpec& spec) override {
		spec_ = spec;
		prepared_ = true;
	}

	void Process(AudioBufferF& buffer) noexcept override {
		if (!prepared_) return;
		buffer.ApplyGain(gain_);
		++processCalls_;
	}

	void Reset() noexcept override {
		processCalls_ = 0;
	}

	[[nodiscard]] ProcessSpec Spec() const noexcept { return spec_; }
	[[nodiscard]] bool Prepared() const noexcept { return prepared_; }
	[[nodiscard]] u64 ProcessCalls() const noexcept { return processCalls_; }

private:
	Sample gain_;
	ProcessSpec spec_{};
	bool prepared_ = false;
	u64 processCalls_ = 0;
};

void TestSpecValid() {
	ProcessSpec s;
	Check(s.Valid(), "default spec valid");
	Check(s.sampleRate == 48000 && s.numChannels == 2, "default spec values");

	ProcessSpec bad;
	bad.sampleRate = 0;
	Check(!bad.Valid(), "zero sample rate invalid");

	ProcessSpec bad2;
	bad2.maxBlockSize = 0;
	Check(!bad2.Valid(), "zero block size invalid");
}

void TestLifecycle() {
	GainProcessor gp(0.5f);
	Check(!gp.Prepared(), "not prepared initially");

	ProcessSpec spec;
	spec.sampleRate = 44100;
	spec.numChannels = 2;
	spec.maxBlockSize = 256;
	gp.Prepare(spec);
	Check(gp.Prepared(), "prepared after Prepare");
	Check(gp.Spec().sampleRate == 44100, "spec captured");

	AudioBufferF buf(2, 4);
	for (std::size_t c = 0; c < 2; ++c)
		for (std::size_t i = 0; i < 4; ++i)
			buf(c, i) = 1.0f;

	gp.Process(buf);
	Check(buf(0, 0) == 0.5f && buf(1, 3) == 0.5f, "gain applied in place");
	Check(gp.ProcessCalls() == 1, "process call counted");

	gp.Process(buf);
	Check(buf(0, 0) == 0.25f, "gain applied twice");
	Check(gp.ProcessCalls() == 2, "process call counted twice");

	gp.Reset();
	Check(gp.ProcessCalls() == 0, "reset clears call count");
}

// A processor used polymorphically through the base interface.
void TestPolymorphicUse() {
	IAudioProcessor* p = new GainProcessor(2.0f);
	ProcessSpec spec;
	p->Prepare(spec);
	AudioBufferF buf(1, 2);
	buf(0, 0) = 0.25f;
	buf(0, 1) = 0.5f;
	p->Process(buf);
	Check(buf(0, 0) == 0.5f && buf(0, 1) == 1.0f, "polymorphic process");
	p->Reset();
	delete p;
}

} // namespace

int main() {
	TestSpecValid();
	TestLifecycle();
	TestPolymorphicUse();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M2.2 processor contract tests passed\n");
	return 0;
}