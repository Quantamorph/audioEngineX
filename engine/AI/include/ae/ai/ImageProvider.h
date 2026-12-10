#pragma once

// audioEngine AI - image provider seam + generation request (M9.1).
//
// The AI subsystem turns a prompt + reference image into a transparent PNG, then
// decomposes that PNG into an AEUIS (real widgets, §14.10). This header defines
// the SDK-independent seams so the pipeline is fully testable without any network
// or model SDK:
//
//   * IImageProvider  - async-by-contract call to a user-configured image model
//                       (Ideogram 4 Transparent, etc.). Real impls wrap HTTP/SDK
//                       calls and are isolated in src; the engine only sees this.
//   * GenerationRequest / GenerationResult - plain value types.
//
// The provider returns encoded PNG bytes (the engine decodes via gfx::Image when
// Skia is present, or treats bytes as opaque). No I/O, no network, no allocation
// contracts here beyond the value types; UI/setup-thread only, not RT.

#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/gfx/Image.h>

#include <vector>

namespace ae::ai {

// User-supplied generation request. `prompt` is the text description; an optional
// reference image (PNG bytes) guides the model. `transparent` requests an alpha
// channel (Ideogram 4 Transparent mode).
struct GenerationRequest {
	String prompt;
	String model;          // e.g. "ideogram-4-transparent"
	bool transparent = true;
	// Request true RGBA output via the provider's transparency parameter
	// (Fal "background":"transparent") where the model supports it.
	bool transparentBackground = false;
	std::vector<u8> referencePng; // optional
	// Requested output size in pixels. The provider maps these to the model's
	// image_size parameter so the generated PNG matches the chosen preset/custom
	// dimensions. Kept positive; a provider falls back to its default if unset.
	int width = 1024;
	int height = 1024;
	// Optional model quality tier (e.g. "low"/"medium"/"high" for gpt-image-2).
	// Empty means the model default; providers include it verbatim when set.
	String quality;
};

// Result of a generation: encoded PNG bytes + the model that produced them.
struct GenerationResult {
	std::vector<u8> pngBytes;
	String model;
};

// Abstract image model. Implementations connect to the user's own AI provider
// (keys supplied at runtime by the Designer). The engine depends only on this
// interface, so the pipeline is testable with a fake and never hard-codes a
// vendor. Implementations MUST NOT be called from the RT thread.
class AE_AI_API IImageProvider {
public:
	virtual ~IImageProvider() = default;

	// Human-readable provider/model id (for logging/UI).
	[[nodiscard]] virtual const char* Name() const noexcept = 0;

	// Generate an image for the request. Returns PNG bytes or an Error.
	// Not real-time safe (may do network / allocate freely).
	[[nodiscard]] virtual Result<GenerationResult> Generate(const GenerationRequest& req) = 0;
};

} // namespace ae::ai