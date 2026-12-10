#pragma once

// audioEngine AI - Fal.ai image provider adapter (M15.1).
//
// A concrete IImageProvider that drives the user's own Fal.ai account (BYOK -
// Bring Your Own Key) to turn a text prompt into a transparent PNG, which the
// AiPipeline then decomposes into an AEUIS. The adapter is SDK-independent and
// network-free by construction: it formats the real Fal.ai REST request and
// parses the JSON response, but performs I/O only through the injected
// IHttpClient seam, so the whole thing is unit-tested with a fake transport.
//
// Two guardrails live here, both BEFORE any HTTP call (so off-topic prompts never
// spend the user's credits):
//
//   * FalProviderConfig::Validate()  - the API key / endpoint must be present.
//   * IsPluginUiPrompt() / FramePluginUiPrompt() (PromptGuard.h) - a lightweight
//     domain gatekeeper + front-panel framing.
//
// Fal.ai runs an async QUEUE: the submit POST returns 202 with status/response
// URLs; the provider polls status_url until COMPLETED, then GETs response_url for
// the final JSON, then GETs the image URL for the raw PNG bytes. All transport is
// the injected IHttpClient seam, so the whole flow is fake-tested with no network.
//
// Credentials NEVER touch .aeproj / .aigen files: the config is runtime/user
// settings only. UI / setup-thread only; NOT real-time safe.

#include <ae/ai/HttpClient.h>
#include <ae/ai/ImageProvider.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>

namespace ae::ai {

// Runtime configuration for the Fal.ai provider. Holds the BYOK credential and
// endpoint; intentionally NOT serialised into project/session files.
struct FalProviderConfig {
	String apiKey;                 // Fal.ai key (runtime only, never persisted)
	String modelId = "openai/gpt-image-2"; // default image model
	String baseUrl = "https://fal.run"; // sync endpoint; override for tests/proxies
	int timeoutMs = 30000;         // per-request timeout
	int maxPolls = 300;            // queue status polls before giving up (~5 min at 1s)

	// Validate the config before any request. Returns a clear typed error when
	// the key is missing or the endpoint/model is malformed.
	[[nodiscard]] Result<void> Validate() const;
};

// Concrete IImageProvider backed by Fal.ai over the IHttpClient seam.
class AE_AI_API FalImageProvider final : public IImageProvider {
public:
	FalImageProvider(FalProviderConfig config, IHttpClient& http);

	[[nodiscard]] const char* Name() const noexcept override { return "fal-ai"; }

	// Validate config -> gate the prompt -> (frame) -> submit -> poll -> fetch
	// result -> download PNG. Returns a typed Error for a missing key, an
	// off-topic prompt, a transport failure, a non-2xx status, or an
	// unparseable/error response body.
	[[nodiscard]] Result<GenerationResult> Generate(const GenerationRequest& req) override;

	// Health-check / key verification using the same seam. Returns Ok() when the
	// endpoint accepts the key, or the first Error otherwise.
	[[nodiscard]] Result<void> ValidateCredentials();

	// Accessors (for tests / UI).
	[[nodiscard]] const FalProviderConfig& Config() const noexcept { return config_; }

	// Build (but do not send) the submit REST request for a framed prompt and an
	// explicit output size. Public so tests can assert header/payload formatting
	// without a transport.
	[[nodiscard]] HttpRequest BuildRequest(const String& framedPrompt, int width,
										   int height, const String& quality,
										   const String& endpointModel,
										   const std::vector<u8>& referencePng,
																				  bool transparentBackground = false) const;

private:
	FalProviderConfig config_;
	IHttpClient& http_;
};

} // namespace ae::ai