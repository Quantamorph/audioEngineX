// M2.3 tests - AudioChain node sequencing. Returns non-zero on failure.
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

// Adds a constant offset to every sample.
class OffsetProcessor final : public IAudioProcessor {
public:
	explicit OffsetProcessor(Sample off) : off_(off) {}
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

void TestChainOrder() {
	AudioChain chain;
	OffsetProcessor add1(1.0f);
	OffsetProcessor mul2(2.0f); // actually adds 2 (name is just a label)
	chain.AddNode(&add1);
	chain.AddNode(&mul2);
	Check(chain.NumNodes() == 2, "two nodes added");

	ProcessSpec spec;
	chain.Prepare(spec);
	Check(chain.Spec().sampleRate == spec.sampleRate, "spec propagated");

	AudioBufferF buf(1, 1);
	buf(0, 0) = 0.0f;
	chain.Process(buf);
	Check(buf(0, 0) == 3.0f, "nodes applied in order (0+1+2)");

	chain.Reset(); // no-op for these nodes, but must not crash
}

void TestEmptyChain() {
	AudioChain chain;
	ProcessSpec spec;
	chain.Prepare(spec);
	AudioBufferF buf(1, 2);
	buf(0, 0) = 0.5f;
	buf(0, 1) = 0.25f;
	chain.Process(buf); // no nodes -> buffer unchanged
	Check(buf(0, 0) == 0.5f && buf(0, 1) == 0.25f, "empty chain is identity");
}

void TestRemoveAll() {
	AudioChain chain;
	OffsetProcessor add1(1.0f);
	chain.AddNode(&add1);
	chain.RemoveAll();
	Check(chain.NumNodes() == 0, "remove all clears nodes");

	ProcessSpec spec;
	chain.Prepare(spec);
	AudioBufferF buf(1, 1);
	buf(0, 0) = 5.0f;
	chain.Process(buf);
	Check(buf(0, 0) == 5.0f, "empty after removeAll is identity");
}

void TestChainPolymorphic() {
	// An AudioChain is itself an IAudioProcessor: chains nest.
	AudioChain inner;
	OffsetProcessor add1(1.0f);
	inner.AddNode(&add1);

	AudioChain outer;
	OffsetProcessor add10(10.0f);
	outer.AddNode(&inner); // inner is an IAudioProcessor
	outer.AddNode(&add10);

	ProcessSpec spec;
	outer.Prepare(spec);
	AudioBufferF buf(1, 1);
	buf(0, 0) = 0.0f;
	outer.Process(buf);
	Check(buf(0, 0) == 11.0f, "nested chain (0+1)+10");
}

} // namespace

int main() {
	TestChainOrder();
	TestEmptyChain();
	TestRemoveAll();
	TestChainPolymorphic();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M2.3 chain tests passed\n");
	return 0;
}