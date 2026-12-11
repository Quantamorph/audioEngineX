#pragma once

// audioEngine Examples - Gain processor.
//
// The simplest useful plugin: stereo gain in dB with click-free smoothing
// (an ae::dsp::OnePoleLowpass tracks the target gain, so automation moves do
// not zipper). Copy this file to start your own effect: implement
// Prepare/Process/Reset + the parameter accessors, then wire it up in
// PluginEntry.cpp.

#include <ae/audio/AudioBuffer.h>
#include <ae/core/Types.h>
#include <ae/dsp/OnePole.h>
#include <ae/plugin/PluginParameter.h>
#include <ae/plugin/PluginProcessor.h>

#include <cmath>
#include <vector>

namespace ae::examples {

class GainProcessor final : public ae::plugin::IPluginProcessor {
public:
	GainProcessor() {
		ae::plugin::PluginParameter p;
		p.name = "Gain";
		p.label = "Gain";
		p.unit = "dB";
		p.minValue = -60.0f;
		p.maxValue = 12.0f;
		p.defaultValue = p.ToNormalized(0.0f); // unity gain (0 dB)
		params_.push_back(p);
		values_.push_back(p.defaultValue);
		UpdateTargetGain();
	}

	// --- IAudioProcessor ---
	void Prepare(const ae::ProcessSpec& spec) override {
		spec_ = spec;
		// 25 Hz one-pole: ~6 ms smoothing - fast enough to feel instant,
		// slow enough to avoid zipper noise.
		smoother_.Prepare(static_cast<f32>(spec.sampleRate), 25.0f);
		PrimeSmoother();
	}

	void Process(ae::AudioBufferF& buffer) noexcept override {
		float* channels[8] = {};
		const u32 chans = static_cast<u32>(buffer.NumChannels());
		const u32 count = chans < 8 ? chans : 8;
		for (u32 c = 0; c < count; ++c) channels[c] = buffer.GetChannel(c);
		ProcessBlock(channels, channels, chans, static_cast<u32>(buffer.NumFrames()));
	}

	void Reset() noexcept override { PrimeSmoother(); }

	// --- IPluginProcessor ---
	bool SetParameter(i32 index, f32 normalized) noexcept override {
		if (index < 0 || index >= NumParameters()) return false;
		values_[static_cast<usize>(index)] = Clamp01(normalized);
		UpdateTargetGain();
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

	// --- MIDI (effects ignore notes; see the Synth example) ---
	void NoteOn(int /*note*/, float /*velocity*/) noexcept {}
	void NoteOff(int /*note*/) noexcept {}

	// Raw-pointer core used by the CLAP/VST3 entry points (zero-copy).
	// `inputs` and `outputs` may be the same pointers (in-place).
	void ProcessBlock(const float* const* inputs, float* const* outputs,
					  u32 numChannels, u32 frames) noexcept {
		for (u32 i = 0; i < frames; ++i) {
			const f32 gain = smoother_.Process(targetGain_);
			for (u32 c = 0; c < numChannels; ++c)
				outputs[c][i] = inputs[c][i] * gain;
		}
	}

private:
	static f32 Clamp01(f32 v) noexcept { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	void UpdateTargetGain() noexcept {
		const f32 db = params_[0].ToReal(values_[0]);
		targetGain_ = std::pow(10.0f, db * 0.05f);
	}

	// Snap the smoother state to the current target (click-free Prepare/Reset).
	void PrimeSmoother() noexcept {
		smoother_.Reset();
		for (int i = 0; i < 10000; ++i) (void)smoother_.Process(targetGain_);
	}

	ae::ProcessSpec spec_;
	ae::dsp::OnePoleLowpass smoother_;
	f32 targetGain_ = 1.0f;
	std::vector<ae::plugin::PluginParameter> params_;
	std::vector<f32> values_;
};

} // namespace ae::examples
