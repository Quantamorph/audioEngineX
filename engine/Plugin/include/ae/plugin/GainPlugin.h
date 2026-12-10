#pragma once

// audioEngine Plugin - minimal reference plugin (unity gain / gain control).
//
// GainPlugin is the "hello world" of audioEngine plugins: a stereo processor
// with one gain parameter. It exists to exercise the full plugin model
// (description + parameters + RT process) and to serve as the template the AI
// code generator and Designer emit. Process() is allocation-free and noexcept.

#include <ae/audio/AudioBuffer.h>
#include <ae/plugin/PluginParameter.h>
#include <ae/plugin/PluginProcessor.h>

#include <cmath>
#include <vector>

namespace ae::plugin {

class GainPlugin final : public IPluginProcessor {
public:
	GainPlugin() {
		PluginParameter p;
		p.name = "Gain";
		p.label = "Gain";
		p.unit = "dB";
		p.defaultValue = 0.5f;
		p.minValue = -60.0f;
		p.maxValue = 0.0f;
		params_.push_back(p);
		values_.push_back(p.defaultValue);
	}

	// --- IAudioProcessor ---
	void Prepare(const ProcessSpec& spec) override {
		spec_ = spec;
		Reset();
	}

	void Process(AudioBufferF& buffer) noexcept override {
		const f32 lin = DbToLinear(params_[0].ToReal(values_[0]));
		const u32 frames = buffer.NumFrames();
		const u32 chans = buffer.NumChannels();
		for (u32 c = 0; c < chans; ++c) {
			f32* ch = buffer.GetChannel(c);
			for (u32 i = 0; i < frames; ++i) ch[i] *= lin;
		}
	}

	void Reset() noexcept override {}

	// --- IPluginProcessor ---
	bool SetParameter(i32 index, f32 normalized) noexcept override {
		if (index < 0 || index >= NumParameters()) return false;
		const f32 n = normalized < 0.0f ? 0.0f : (normalized > 1.0f ? 1.0f : normalized);
		values_[static_cast<usize>(index)] = n;
		return true;
	}

	[[nodiscard]] f32 GetParameter(i32 index) const noexcept override {
		if (index < 0 || index >= NumParameters()) return 0.0f;
		return values_[static_cast<usize>(index)];
	}

	[[nodiscard]] i32 NumParameters() const noexcept override {
		return static_cast<i32>(params_.size());
	}

	[[nodiscard]] const std::vector<PluginParameter>& Parameters() const noexcept { return params_; }

	[[nodiscard]] PluginDescription MakeDescription() const {
		PluginDescription d;
		d.name = "Gain";
		d.vendor = "audioEngine";
		d.bundleId = "com.audioengine.gain";
		d.uniqueId = "AeGn";
		return d;
	}

private:
	static f32 DbToLinear(f32 db) noexcept {
		return std::pow(10.0f, db * 0.05f);
	}

	ProcessSpec spec_;
	std::vector<PluginParameter> params_;
	std::vector<f32> values_;
};

} // namespace ae::plugin