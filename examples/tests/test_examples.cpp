// audioEngine Examples - processor smoke tests.
//
// Verifies the three example processors behave (gain math, synth voice,
// lowpass attenuation) through the plain IPluginProcessor/AudioBuffer path -
// the same path the CLAP/VST3 entry points drive via ProcessBlock. Registered
// in CTest as ae_examples_test; also serves as a regression test that the
// example DSP code keeps compiling and sounding right.

#include "../EQ/EqProcessor.h"
#include "../Gain/GainProcessor.h"
#include "../Synth/SynthProcessor.h"

#include <ae/audio/AudioBuffer.h>
#include <ae/core/Types.h>

#include <cmath>
#include <cstdio>

namespace {

int g_failures = 0;

void Check(bool ok, const char* what) {
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

ae::ProcessSpec Spec(ae::u32 channels, ae::u32 maxBlock) {
	ae::ProcessSpec s;
	s.sampleRate = 48000;
	s.numChannels = channels;
	s.maxBlockSize = maxBlock;
	return s;
}

void Fill(ae::AudioBufferF& buf, float value) {
	for (ae::usize c = 0; c < buf.NumChannels(); ++c) {
		float* ch = buf.GetChannel(c);
		for (ae::usize i = 0; i < buf.NumFrames(); ++i) ch[i] = value;
	}
}

void FillSine(ae::AudioBufferF& buf, float freqHz, float sampleRate, ae::usize startFrame) {
	for (ae::usize c = 0; c < buf.NumChannels(); ++c) {
		float* ch = buf.GetChannel(c);
		for (ae::usize i = 0; i < buf.NumFrames(); ++i) {
			const float t = static_cast<float>(startFrame + i) / sampleRate;
			ch[i] = std::sin(6.2831853f * freqHz * t);
		}
	}
}

float MaxAbs(const ae::AudioBufferF& buf) {
	float m = 0.0f;
	for (ae::usize c = 0; c < buf.NumChannels(); ++c) {
		const float* ch = buf.GetChannel(c);
		for (ae::usize i = 0; i < buf.NumFrames(); ++i) {
			const float a = std::fabs(ch[i]);
			if (a > m) m = a;
		}
	}
	return m;
}

float Rms(const ae::AudioBufferF& buf) {
	double sum = 0.0;
	ae::usize n = 0;
	for (ae::usize c = 0; c < buf.NumChannels(); ++c) {
		const float* ch = buf.GetChannel(c);
		for (ae::usize i = 0; i < buf.NumFrames(); ++i) {
			sum += static_cast<double>(ch[i]) * ch[i];
			++n;
		}
	}
	return n > 0 ? static_cast<float>(std::sqrt(sum / static_cast<double>(n))) : 0.0f;
}

void TestGain() {
	ae::examples::GainProcessor gain;
	gain.Prepare(Spec(2, 512));
	Check(gain.NumParameters() == 1, "gain: one parameter");

	ae::AudioBufferF buf(2, 512);

	// Unity gain (0 dB): after the smoother settles, output == input.
	const float unity = gain.Parameters()[0].ToNormalized(0.0f);
	Check(gain.SetParameter(0, unity), "gain: set unity");
	Fill(buf, 0.5f);
	for (int b = 0; b < 20; ++b) {
		gain.Process(buf);
		Fill(buf, 0.5f); // Process is in-place; refill for the next block
	}
	gain.Process(buf);
	Check(std::fabs(MaxAbs(buf) - 0.5f) < 1e-3f, "gain: unity passes signal");

	// -60 dB: output drops to ~0.1% of input.
	Check(gain.SetParameter(0, gain.Parameters()[0].ToNormalized(-60.0f)), "gain: set -60dB");
	Fill(buf, 0.5f);
	for (int b = 0; b < 20; ++b) {
		gain.Process(buf);
		Fill(buf, 0.5f);
	}
	gain.Process(buf);
	Check(MaxAbs(buf) < 0.002f, "gain: -60dB attenuates");

	Check(!gain.SetParameter(5, 0.5f), "gain: out-of-range index rejected");
}

void TestSynth() {
	ae::examples::SynthProcessor synth;
	synth.Prepare(Spec(2, 512));
	Check(synth.NumParameters() == 1, "synth: one parameter");

	ae::AudioBufferF buf(2, 512);

	// Silence before any note (input garbage must be overwritten, not passed).
	Fill(buf, 0.9f);
	synth.Process(buf);
	Check(MaxAbs(buf) < 1e-6f, "synth: silent before note-on");

	// Note on (A4): voice sounds, bounded by level * velocity.
	synth.NoteOn(69, 1.0f);
	Fill(buf, 0.9f);
	for (int b = 0; b < 10; ++b) synth.Process(buf);
	Check(Rms(buf) > 0.1f, "synth: note-on produces audio");
	Check(MaxAbs(buf) <= 1.0f, "synth: output bounded");

	// Note off: release drains to silence.
	synth.NoteOff(69);
	for (int b = 0; b < 40; ++b) synth.Process(buf);
	Check(MaxAbs(buf) < 1e-3f, "synth: release drains to silence");
}

void TestEq() {
	ae::examples::EqProcessor eq;
	eq.Prepare(Spec(2, 512));
	Check(eq.NumParameters() == 2, "eq: two parameters");

	// Cutoff 100 Hz: a 5 kHz sine is heavily attenuated...
	Check(eq.SetParameter(0, eq.Parameters()[0].ToNormalized(100.0f)), "eq: set cutoff");
	ae::AudioBufferF buf(2, 512);
	ae::usize frame = 0;
	for (int b = 0; b < 10; ++b) {
		FillSine(buf, 5000.0f, 48000.0f, frame);
		frame += buf.NumFrames();
		eq.Process(buf);
	}
	Check(Rms(buf) < 0.01f, "eq: 5kHz attenuated at 100Hz cutoff");

	// ...while a 50 Hz sine passes mostly untouched.
	eq.Reset();
	frame = 0;
	for (int b = 0; b < 10; ++b) {
		FillSine(buf, 50.0f, 48000.0f, frame);
		frame += buf.NumFrames();
		eq.Process(buf);
	}
	Check(Rms(buf) > 0.5f, "eq: 50Hz passes at 100Hz cutoff");
}

} // namespace

int main() {
	TestGain();
	TestSynth();
	TestEq();
	if (g_failures == 0) std::printf("ae_examples_test: all checks passed\n");
	return g_failures == 0 ? 0 : 1;
}
