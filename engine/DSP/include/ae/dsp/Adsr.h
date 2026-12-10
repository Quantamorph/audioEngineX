#pragma once

// audioEngine DSP - ADSR envelope generator.
//
// Attack / Decay / Sustain / Release linear envelope. Times are in seconds and
// converted to per-sample increments in Prepare()/setters (control-rate).
// Process() is a single branch + add, allocation-free and RT-safe.
//
// Gate semantics: GateOn() starts Attack; GateOff() starts Release. While the
// gate is held after Attack, the envelope runs Decay toward the Sustain level
// and holds there until Release.

#include <ae/core/Types.h>
#include <ae/dsp/Math.h>

namespace ae::dsp {

class Adsr {
public:
	enum class Stage { Idle, Attack, Decay, Sustain, Release };

	void Prepare(f32 sampleRate) noexcept {
		sampleRate_ = sampleRate > 0.0f ? sampleRate : 1.0f;
		Recalc();
	}

	// Set segment times (seconds) and sustain level [0,1].
	void SetAttack(f32 sec) noexcept { attack_ = sec; Recalc(); }
	void SetDecay(f32 sec) noexcept { decay_ = sec; Recalc(); }
	void SetSustain(f32 level) noexcept { sustain_ = Clamp(level, 0.0f, 1.0f); }
	void SetRelease(f32 sec) noexcept { release_ = sec; Recalc(); }

	void GateOn() noexcept {
		value_ = 0.0f;
		if (attackInc_ >= 1.0f) { value_ = 1.0f; stage_ = Stage::Decay; }
		else stage_ = Stage::Attack;
	}

	void GateOff() noexcept {
		if (stage_ == Stage::Idle) return;
		// Release from the current level (not the sustain level).
		releaseInc_ = release_ > 0.0f ? value_ / (release_ * sampleRate_) : value_;
		stage_ = Stage::Release;
	}

	[[nodiscard]] f32 Process() noexcept {
		switch (stage_) {
		case Stage::Attack:
			value_ += attackInc_;
			if (value_ >= 1.0f - 1e-4f) { value_ = 1.0f; stage_ = Stage::Decay; }
			break;
		case Stage::Decay:
			if (decayInc_ <= 0.0f) { value_ = sustain_; stage_ = Stage::Sustain; break; }
			value_ -= decayInc_;
			if (value_ <= sustain_ + 1e-6f) { value_ = sustain_; stage_ = Stage::Sustain; }
			break;
		case Stage::Sustain:
			break;
		case Stage::Release:
			value_ -= releaseInc_;
			if (value_ <= 1e-4f) { value_ = 0.0f; stage_ = Stage::Idle; }
			break;
		case Stage::Idle:
			value_ = 0.0f;
			break;
		}
		return value_;
	}

	[[nodiscard]] Stage CurrentStage() const noexcept { return stage_; }
	[[nodiscard]] f32 Value() const noexcept { return value_; }
	[[nodiscard]] bool IsIdle() const noexcept { return stage_ == Stage::Idle; }

private:
	void Recalc() noexcept {
		const f32 sr = sampleRate_ > 0.0f ? sampleRate_ : 1.0f;
		attackInc_ = attack_ > 0.0f ? 1.0f / (attack_ * sr) : 1.0f;
		decayInc_ = decay_ > 0.0f ? (1.0f - sustain_) / (decay_ * sr) : (1.0f - sustain_);
		releaseInc_ = release_ > 0.0f ? sustain_ / (release_ * sr) : sustain_;
	}

	f32 sampleRate_ = 48000.0f;
	f32 attack_ = 0.01f, decay_ = 0.1f, release_ = 0.2f;
	f32 sustain_ = 0.7f;
	f32 attackInc_ = 0.0f, decayInc_ = 0.0f, releaseInc_ = 0.0f;
	f32 value_ = 0.0f;
	Stage stage_ = Stage::Idle;
};

} // namespace ae::dsp