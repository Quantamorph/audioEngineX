#pragma once

// audioEngine Examples - EQ processor.
//
// A stereo lowpass filter built on ae::dsp::Biquad (RBJ cookbook): one biquad
// per channel, Cutoff (Hz) + Resonance (Q) parameters. Copy this file to
// start your own filter/EQ plugin.
//
// Note: PluginParameter ranges are linear, so the Cutoff knob sweeps linearly
// in Hz (most of the travel is above 10 kHz). Real EQs usually map the
// normalized value logarithmically inside the processor - the host still
// displays the linear min/max, so keep the mapping in the processor only.

#include <ae/audio/AudioBuffer.h>
#include <ae/core/Types.h>
#include <ae/dsp/Biquad.h>
#include <ae/plugin/PluginParameter.h>
#include <ae/plugin/PluginProcessor.h>

#include <vector>

namespace ae::examples {

class EqProcessor final : public ae::plugin::IPluginProcessor {
public:
	EqProcessor() {
		ae::plugin::PluginParameter cutoff;
		cutoff.name = "Cutoff";
		cutoff.label = "Cutoff";
		cutoff.unit = "Hz";
		cutoff.minValue = 20.0f;
		cutoff.maxValue = 20000.0f;
		cutoff.defaultValue = cutoff.ToNormalized(1000.0f);
		params_.push_back(cutoff);
		values_.push_back(cutoff.defaultValue);

		ae::plugin::PluginParameter resonance;
		resonance.name = "Resonance";
		resonance.label = "Resonance";
		resonance.unit = "Q";
		resonance.minValue = 0.5f;
		resonance.maxValue = 10.0f;
		resonance.defaultValue = resonance.ToNormalized(0.7071f);
		params_.push_back(resonance);
		values_.push_back(resonance.defaultValue);
	}

	// --- IAudioProcessor ---
	void Prepare(const ae::ProcessSpec& spec) override {
		spec_ = spec;
		biquads_.assign(spec.numChannels, ae::dsp::Biquad{});
		for (auto& bq : biquads_)
			bq.Prepare(static_cast<f32>(spec.sampleRate), ae::dsp::BiquadType::Lowpass,
					   CutoffHz(), ResonanceQ());
	}

	void Process(ae::AudioBufferF& buffer) noexcept override {
		float* channels[8] = {};
		const u32 chans = static_cast<u32>(buffer.NumChannels());
		const u32 count = chans < 8 ? chans : 8;
		for (u32 c = 0; c < count; ++c) channels[c] = buffer.GetChannel(c);
		ProcessBlock(channels, channels, chans, static_cast<u32>(buffer.NumFrames()));
	}

	void Reset() noexcept override {
		for (auto& bq : biquads_) bq.Reset();
	}

	// --- IPluginProcessor ---
	bool SetParameter(i32 index, f32 normalized) noexcept override {
		if (index < 0 || index >= NumParameters()) return false;
		values_[static_cast<usize>(index)] = Clamp01(normalized);
		// Control-rate coefficient update (cos/sin here, never in ProcessBlock).
		for (auto& bq : biquads_) {
			bq.SetFrequency(CutoffHz());
			bq.SetQ(ResonanceQ());
		}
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

	// Magnitude response of channel 0's biquad at freqHz (for editor curves).
	[[nodiscard]] f32 MagnitudeResponse(f32 freqHz) const noexcept {
		return biquads_.empty() ? 1.0f : biquads_[0].MagnitudeResponse(freqHz);
	}

	// Raw-pointer core used by the CLAP/VST3 entry points (zero-copy).
	// `inputs` and `outputs` may be the same pointers (in-place).
	void ProcessBlock(const float* const* inputs, float* const* outputs,
					  u32 numChannels, u32 frames) noexcept {
		for (u32 c = 0; c < numChannels; ++c) {
			if (c < biquads_.size()) {
				ae::dsp::Biquad& bq = biquads_[c];
				for (u32 i = 0; i < frames; ++i)
					outputs[c][i] = bq.Process(inputs[c][i]);
			} else {
				// More channels than prepared: pass through untouched.
				for (u32 i = 0; i < frames; ++i) outputs[c][i] = inputs[c][i];
			}
		}
	}

private:
	static f32 Clamp01(f32 v) noexcept { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	[[nodiscard]] f32 CutoffHz() const noexcept { return params_[0].ToReal(values_[0]); }
	[[nodiscard]] f32 ResonanceQ() const noexcept { return params_[1].ToReal(values_[1]); }

	ae::ProcessSpec spec_;
	std::vector<ae::dsp::Biquad> biquads_;
	std::vector<ae::plugin::PluginParameter> params_;
	std::vector<f32> values_;
};

} // namespace ae::examples
