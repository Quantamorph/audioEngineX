// M2.4 tests - IAudioDevice contract via a fake backend. Returns non-zero on failure.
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

// Fake device: models the Open/Start/Stop/Close lifecycle and lets the test
// pump a buffer through the registered callback synchronously. This mirrors how
// a real backend (in Platform) would drive the client on the RT thread.
class FakeDevice final : public IAudioDevice {
public:
	bool Open(const DeviceConfig& config) override {
		if (config.blockSize == 0 || config.numChannels == 0) return false;
		config_ = config;
		opened_ = true;
		return true;
	}

	bool Start() override {
		if (!opened_) return false;
		running_ = true;
		return true;
	}

	void Stop() override { running_ = false; }
	void Close() override { opened_ = false; running_ = false; }
	[[nodiscard]] bool IsRunning() const noexcept override { return running_; }
	[[nodiscard]] DeviceConfig Config() const noexcept override { return config_; }

	// Test helper: invoke the callback once with a correctly-sized buffer.
	void Pump() {
		AudioBufferF buf(config_.numChannels, config_.blockSize);
		callback_(buf);
	}

	AudioCallback& Callback() { return callback_; }

private:
	DeviceConfig config_{};
	AudioCallback callback_;
	bool opened_ = false;
	bool running_ = false;
};

// Simple offset node local to this test (avoids cross-TU coupling).
class OffsetNode final : public IAudioProcessor {
public:
	explicit OffsetNode(Sample off) : off_(off) {}
	void Prepare(const ProcessSpec&) override {}
	void Process(AudioBufferF& buffer) noexcept override {
		for (std::size_t c = 0; c < buffer.NumChannels(); ++c) {
			Sample* ch = buffer.GetChannel(c);
			for (std::size_t i = 0; i < buffer.NumFrames(); ++i)
				ch[i] += off_;
		}
	}
	void Reset() noexcept override {}

private:
	Sample off_;
};

void TestLifecycle() {
	FakeDevice dev;
	DeviceConfig cfg;
	cfg.sampleRate = 44100;
	cfg.numChannels = 2;
	cfg.blockSize = 128;
	cfg.isInput = false;

	Check(dev.Open(cfg), "open succeeds");
	Check(dev.Config().sampleRate == 44100, "config captured");
	Check(!dev.IsRunning(), "not running before start");
	Check(dev.Start(), "start succeeds");
	Check(dev.IsRunning(), "running after start");
	dev.Stop();
	Check(!dev.IsRunning(), "stopped after stop");
	dev.Close();
}

void TestOpenRejectsInvalid() {
	FakeDevice dev;
	DeviceConfig bad;
	bad.blockSize = 0;
	Check(!dev.Open(bad), "open rejects zero block size");
}

void TestCallbackDrivesChain() {
	FakeDevice dev;
	DeviceConfig cfg;
	cfg.numChannels = 1;
	cfg.blockSize = 4;
	dev.Open(cfg);

	// Build a chain that adds 1.0 to each sample, wire it as the device callback.
	AudioChain chain;
	OffsetNode add1(1.0f);
	chain.AddNode(&add1);
	ProcessSpec spec;
	spec.numChannels = cfg.numChannels;
	spec.maxBlockSize = cfg.blockSize;
	chain.Prepare(spec);

	dev.Callback() = [&chain](AudioBufferF& b) { chain.Process(b); };

	dev.Start();
	dev.Pump(); // one RT-style callback

	// Re-pump with a fresh buffer to inspect the result deterministically.
	AudioBufferF inspect(1, 4);
	dev.Callback()(inspect);
	Check(inspect(0, 0) == 1.0f && inspect(0, 3) == 1.0f, "chain ran via device");
}

} // namespace

int main() {
	TestLifecycle();
	TestOpenRejectsInvalid();
	TestCallbackDrivesChain();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M2.4 device tests passed\n");
	return 0;
}