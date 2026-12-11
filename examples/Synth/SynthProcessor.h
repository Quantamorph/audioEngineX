#pragma once

// audioEngine Examples - Synth processor.
//
// A minimal monophonic synth voice: ae::dsp::SineOscillator shaped by an
// ae::dsp::Adsr envelope, triggered by MIDI notes (NoteOn/NoteOff, called by
// the CLAP/VST3 entry points). One Level parameter. Copy this file to start
// your own instrument.

#include <ae/audio/AudioBuffer.h>
#include <ae/core/Types.h>
#include <ae/dsp/Adsr.h>
#include <ae/dsp/Oscillator.h>
#include <ae/plugin/PluginParameter.h>
#include <ae/plugin/PluginProcessor.h>

#include <cmath>
#include <vector>

namespace ae::examples {

class SynthProcessor final : public ae::plugin::IPluginProcessor {
public:
	SynthProcessor() {
		ae::plugin::PluginParameter p;
		p.name = "Level";
		p.label = "Level";
		p.unit = "%";
		p.minValue = 0.0f;
		p.maxValue = 100.0f;
		p.defaultValue = p.ToNormalized(80.0f);
		params_.push_back(p);
		values_.push_back(p.defaultValue);
		UpdateLevel();
	}

	// --- IAudioProcessor ---
	void Prepare(const ae::ProcessSpec& spec) override {
		spec_ = spec;
		osc_.Prepare(static_cast<f32>(spec.sampleRate), 440.0f);
		env_.Prepare(static_cast<f32>(spec.sampleRate));
		env_.SetAttack(0.01f);
		env_.SetDecay(0.15f);
		env_.SetSustain(0.75f);
		env_.SetRelease(0.25f);
		Reset();
	}

	void Process(ae::AudioBufferF& buffer) noexcept override {
		float* channels[8] = {};
		const u32 chans = static_cast<u32>(buffer.NumChannels());
		const u32 count = chans < 8 ? chans : 8;
		for (u32 c = 0; c < count; ++c) channels[c] = buffer.GetChannel(c);
		// Synths generate audio: input pointers are ignored by ProcessBlock.
		ProcessBlock(channels, channels, chans, static_cast<u32>(buffer.NumFrames()));
	}

	void Reset() noexcept override {
		env_.GateOff();
		// Drain the release so the next note starts from silence.
		for (int i = 0; i < 48000 * 2 && !env_.IsIdle(); ++i) (void)env_.Process();
		osc_.Reset();
	}

	// --- IPluginProcessor ---
	bool SetParameter(i32 index, f32 normalized) noexcept override {
		if (index < 0 || index >= NumParameters()) return false;
		values_[static_cast<usize>(index)] = Clamp01(normalized);
		UpdateLevel();
		return true;
	}

	[[nodiscard]] f32 GetParameter(i32 index) const noexcept override {
		if (index < 0 || index >= NumParameters()) return 0.0f;
		return values_[static_cast<usize>(index)];
	}

	[[nodiscard]] i32 NumParameters() const noexcept override {
		return static_cast<i32>(params_.size());
	}

	[[nodiscard]] const std::vector<ae::plugin::PluginParameter>& Parameters() const noexcept {
		return params_;
	}

	// --- MIDI voice control (called by the entry points) ---
	void NoteOn(int note, float velocity) noexcept {
		const f32 freq = 440.0f * std::pow(2.0f, static_cast<f32>(note - 69) / 12.0f);
		osc_.SetFrequency(freq);
		velocity_ = velocity;
		env_.GateOn();
	}

	void NoteOff(int /*note*/) noexcept { env_.GateOff(); }

	// Raw-pointer core used by the CLAP/VST3 entry points (zero-copy).
	// `inputs` is ignored (may be nullptr): the voice renders into `outputs`.
	void ProcessBlock(const float* const* /*inputs*/, float* const* outputs,
					  u32 numChannels, u32 frames) noexcept {
		for (u32 i = 0; i < frames; ++i) {
			const f32 s = osc_.Process() * env_.Process() * level_ * velocity_;
			for (u32 c = 0; c < numChannels; ++c) outputs[c][i] = s;
		}
	}

private:
	static f32 Clamp01(f32 v) noexcept { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	void UpdateLevel() noexcept { level_ = params_[0].ToReal(values_[0]) * 0.01f; }

	ae::ProcessSpec spec_;
	ae::dsp::SineOscillator osc_;
	ae::dsp::Adsr env_;
	f32 velocity_ = 1.0f;
	f32 level_ = 0.8f;
	std::vector<ae::plugin::PluginParameter> params_;
	std::vector<f32> values_;
};

} // namespace ae::examples
