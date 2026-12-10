#pragma once

// audioEngine AI - shared prompt domain guardrail (M15.3).
//
// Both image providers (Fal.ai, OpenAI gpt-image) must reject off-topic prompts
// BEFORE any HTTP call so the user is never charged for a non-plugin-UI image,
// and must frame a valid prompt with front-panel tokens while preserving intent.
// That logic is vendor-neutral and lives here so the providers stay thin.

#include <ae/ai/ImageProvider.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>

namespace ae::ai {

// Lightweight domain gatekeeper: is this prompt about an audio-plugin UI?
// Rejects obvious off-topic subjects (landscapes, forests, mountains, portraits,
// food, etc.) locally so the provider is never charged for them.
[[nodiscard]] bool IsPluginUiPrompt(const String& prompt);

// Wrap/append plugin-UI framing tokens to a valid prompt while preserving the
// user's original intent (front panel, knobs/faders/meters, orthographic view).
[[nodiscard]] String FramePluginUiPrompt(const String& prompt);

} // namespace ae::ai