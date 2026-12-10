// audioEngine AI - shared prompt domain guardrail implementation (M15.3).
//
// Vendor-neutral gatekeeper + framing used by every image provider. Kept in its
// own TU so Fal and OpenAI share one implementation and the providers stay thin.

#include <ae/ai/PromptGuard.h>

#include <algorithm>
#include <cctype>
#include <span>
#include <string>
#include <string_view>

namespace ae::ai {

namespace {

// Lower-cased token scan.
bool ContainsAny(const std::string& hay, std::span<const std::string_view> needles) {
	for (std::string_view n : needles)
		if (hay.find(n) != std::string::npos) return true;
	return false;
}

constexpr std::string_view kFraming =
	", audio plugin front panel UI, knobs, faders and meters, "
	"clean orthographic front view, centered layout, high detail";

} // namespace

bool IsPluginUiPrompt(const String& prompt) {
	const std::string p = prompt.ToLower().Std();
	if (p.empty()) return false;

	// Strong audio/plugin intent - accept immediately.
	static constexpr std::string_view kAudio[] = {
		"plugin", "vst", "au ", "aax", "clap", "audio", "synth", "sampler",
		"equalizer", "eq ", "compressor", "reverb", "delay", "chorus", "flanger",
		"phaser", "distortion", "limiter", "gate", "filter", "oscillator",
		"envelope", "lfo", "midi", "mixer", "fader", "knob", "meter",
		"amp ", "pedal", "modulator", "vca", "vcf", "adsr"};
	if (ContainsAny(p, kAudio)) return true;

	// Off-topic subjects - reject so we never hit the network / spend credits.
	static constexpr std::string_view kOffTopic[] = {
		"landscape", "forest", "mountain", "portrait", "sunset", "sunrise",
		"ocean", "beach", "desert", "cityscape", "flower", "garden", "river",
		"waterfall", "sky", "cloud", "animal", "cat", "dog", "bird", "person",
		"man ", "woman", "child", "food", "pizza", "burger", "car ", "house",
		"building", "planet", "galaxy", "space", "abstract art"};
	if (ContainsAny(p, kOffTopic)) return false;

	// Default: only accept when an explicit UI word is present.
	static constexpr std::string_view kUi[] = {
		"ui", "interface", "panel", "front panel", "layout", "widget",
		"control", "screen", "display"};
	return ContainsAny(p, kUi);
}

String FramePluginUiPrompt(const String& prompt) {
	std::string p = prompt.Std();
	while (!p.empty() && std::isspace(static_cast<unsigned char>(p.back()))) p.pop_back();
	return String(p + std::string(kFraming));
}

} // namespace ae::ai