// audioEngine AI - Fal.ai image provider adapter implementation (M15.3).
//
// Formats the real Fal.ai QUEUE REST flow, performs I/O only through the injected
// IHttpClient seam, and parses the JSON into PNG bytes. The domain gatekeeper +
// prompt framing (PromptGuard) run BEFORE any HTTP call so off-topic prompts never
// spend the user's credits. No transport is hard-coded; tests inject a fake.
//
// Queue flow: POST submit -> 202 {status_url, response_url}; poll status_url until
// status==COMPLETED; GET response_url -> {images[0].url}; GET that url -> PNG bytes.

#include <ae/ai/FalImageProvider.h>

#include <ae/ai/PromptGuard.h>
#include <ae/core/Json.h>

#include <cctype>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace ae::ai {

namespace {

// GET helper through the seam; returns the 2xx body or a typed error. Fal's
// queue status/response endpoints require the same Key auth as submit, so the
// caller passes the API key and it is sent on every poll/download.
Result<String> GetBody(IHttpClient& http, const String& url,
					   const String& apiKey) {
	HttpRequest req;
	req.method = "GET";
	req.url = url;
	if (!apiKey.Empty())
		req.headers.emplace_back(String("Authorization"),
								 String("Key " + apiKey.Std()));
	auto resp = http.Execute(req);
	if (!resp.HasValue()) return Error(resp.Error());
	if (resp.Value().statusCode == 404)
		return Error(String("Fal.ai 404 on GET " + url.Std() +
						   " (the model id may not exist or is not enabled for your account)"));
	if (resp.Value().statusCode < 200 || resp.Value().statusCode >= 300)
		return Error(String("Fal.ai HTTP " +
							std::to_string(resp.Value().statusCode) + " on GET " + url.Std()));
	return resp.Value().body;
}

} // namespace

Result<void> FalProviderConfig::Validate() const {
	if (apiKey.Empty())
		return Error(String("Fal.ai API key is missing (set it in user settings)"));
	// A key with internal whitespace is almost certainly malformed.
	const std::string& k = apiKey.Std();
	if (std::any_of(k.begin(), k.end(),
					[](unsigned char c) { return std::isspace(c) != 0; }))
		return Error(String("Fal.ai API key is malformed (contains whitespace)"));
	if (modelId.Empty())
		return Error(String("Fal.ai model id is empty"));
	if (baseUrl.Empty())
		return Error(String("Fal.ai base URL is empty"));
	if (timeoutMs <= 0)
		return Error(String("Fal.ai timeout must be positive"));
	return Ok();
}

FalImageProvider::FalImageProvider(FalProviderConfig config, IHttpClient& http)
	: config_(std::move(config)), http_(http) {}

HttpRequest FalImageProvider::BuildRequest(const String& framedPrompt, int width,
											int height, const String& quality,
											const String& endpointModel,
											const std::vector<u8>& referencePng,
																				   bool transparentBackground) const {
	Json payload = Json::Object();
	payload.Set("prompt", Json(framedPrompt));
	payload.Set("output_format", Json(String("png")));

	const String& model = !endpointModel.Empty() ? endpointModel : config_.modelId;

	// nano-banana-3 has no image_size/quality parameters: size is controlled
	// only by an aspect_ratio enum plus a resolution tier (1K/2K/4K/8K). Send
	// the enum ratio nearest to the requested W x H at the locked 1K tier.
	if (model.StartsWith("google/nano-banana-3")) {
		static const struct {
			const char* ratio;
			double value;
		} kNanoRatios[] = {
			{ "21:9", 21.0 / 9.0 }, { "16:9", 16.0 / 9.0 }, { "3:2", 3.0 / 2.0 },
			{ "4:3", 4.0 / 3.0 },   { "5:4", 5.0 / 4.0 },   { "1:1", 1.0 },
			{ "4:5", 4.0 / 5.0 },   { "3:4", 3.0 / 4.0 },   { "2:3", 2.0 / 3.0 },
			{ "9:16", 9.0 / 16.0 }, { "4:1", 4.0 },         { "1:4", 1.0 / 4.0 },
			{ "8:1", 8.0 },         { "1:8", 1.0 / 8.0 },
		};
		const double r = (width > 0 && height > 0)
							 ? static_cast<double>(width) / static_cast<double>(height)
							 : 1.0;
		const char* best = "1:1";
		double bestDiff = 1e100;
		for (const auto& e : kNanoRatios) {
			const double d = std::abs(std::log(r) - std::log(e.value));
			if (d < bestDiff) {
				bestDiff = d;
				best = e.ratio;
			}
		}
		payload.Set("aspect_ratio", Json(String(best)));
		payload.Set("resolution", Json(String("1K")));
		// True RGBA output (requires output_format png, set above).
		if (transparentBackground)
			payload.Set("background", Json(String("transparent")));
	} else {
	// gpt-image-2 requires both dimensions to be multiples of 16, max edge
	// 3840px, and total pixels in [655360, 8294400]. The Designer presets are
	// small (e.g. 640x480 = 307200 px), so scale the requested size up to the
	// minimum pixel budget while preserving the chosen aspect ratio, then round
	// each edge to a multiple of 16.
	int outW = width > 0 ? width : 1024;
	int outH = height > 0 ? height : 1024;
	{
		const double minPixels = 655360.0;
		const double maxPixels = 8294400.0;
		double px = static_cast<double>(outW) * static_cast<double>(outH);
		if (px < minPixels && outW > 0 && outH > 0) {
			const double s = std::sqrt(minPixels / px);
			outW = static_cast<int>(outW * s);
			outH = static_cast<int>(outH * s);
			px = static_cast<double>(outW) * static_cast<double>(outH);
		}
		if (px > maxPixels && outW > 0 && outH > 0) {
			const double s = std::sqrt(maxPixels / px);
			outW = static_cast<int>(outW * s);
			outH = static_cast<int>(outH * s);
		}
		// Round to nearest multiple of 16, clamped to [16, 3840].
		auto round16 = [](int v) {
			int r = ((v + 8) / 16) * 16;
			if (r < 16) r = 16;
			if (r > 3840) r = 3840;
			return r;
		};
		outW = round16(outW);
		outH = round16(outH);
		// Rounding to 16 can nudge the total back out of budget; correct by
		// bumping the edges in 16px steps until within [minPixels, maxPixels].
		while (static_cast<double>(outW) * outH < minPixels) {
			if (outW <= outH) { if (outW + 16 <= 3840) outW += 16; else break; }
			else { if (outH + 16 <= 3840) outH += 16; else break; }
		}
		while (static_cast<double>(outW) * outH > maxPixels) {
			if (outW > outH) { if (outW - 16 >= 16) outW -= 16; else break; }
			else { if (outH - 16 >= 16) outH -= 16; else break; }
		}
	}

	Json imageSize = Json::Object();
	imageSize.Set("width", Json(outW));
	imageSize.Set("height", Json(outH));
	payload.Set("image_size", std::move(imageSize));

	if (!quality.Empty()) payload.Set("quality", Json(quality));

	// Only gpt-image-2 endpoints accept background=transparent; Flux has no
	// transparency parameter (the UI blocks those models for this feature).
	if (transparentBackground && model.StartsWith("openai/gpt-image-2"))
		payload.Set("background", Json(String("transparent")));
	} // else (non-nano models)

	// Edit models (e.g. openai/gpt-image-2/edit) require a reference image; pass
	// it as a base64 data URL. Text-to-image leaves this empty.
	if (!referencePng.empty()) {
		static const char* kB64 =
			"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string enc;
		enc.reserve(((referencePng.size() + 2) / 3) * 4);
		size_t i = 0;
		for (; i + 2 < referencePng.size(); i += 3) {
			const u32 n = (static_cast<u32>(referencePng[i]) << 16) |
						(static_cast<u32>(referencePng[i + 1]) << 8) |
						static_cast<u32>(referencePng[i + 2]);
			enc.push_back(kB64[(n >> 18) & 0x3F]);
			enc.push_back(kB64[(n >> 12) & 0x3F]);
			enc.push_back(kB64[(n >> 6) & 0x3F]);
			enc.push_back(kB64[n & 0x3F]);
		}
		if (i < referencePng.size()) {
			u32 n = static_cast<u32>(referencePng[i]) << 16;
			const bool two = (i + 1) < referencePng.size();
			if (two) n |= static_cast<u32>(referencePng[i + 1]) << 8;
			enc.push_back(kB64[(n >> 18) & 0x3F]);
			enc.push_back(kB64[(n >> 12) & 0x3F]);
			enc.push_back(two ? kB64[(n >> 6) & 0x3F] : '=');
			enc.push_back('=');
		}
		// The edit endpoints take "image_urls": an array of image URLs. A base64
		// data URI is accepted as a URL element, so no separate upload is needed.
		Json refArr = Json::Array();
		refArr.PushBack(Json(String("data:image/png;base64," + enc)));
		payload.Set("image_urls", std::move(refArr));
	}

	HttpRequest req;
	req.method = "POST";
	req.url = config_.baseUrl.Std() + "/" + model.Std();
	req.headers.emplace_back(String("Authorization"),
							 String("Key " + config_.apiKey.Std()));
	req.headers.emplace_back(String("Content-Type"), String("application/json"));
	req.body = payload.Dump(false);
	return req;
}

Result<GenerationResult> FalImageProvider::Generate(const GenerationRequest& req) {
	// 1) Config gate (key present + well-formed) BEFORE any I/O.
	if (auto v = config_.Validate(); !v) return Error(v.Error());

	// 2) Domain gatekeeper - reject off-topic prompts locally (0 HTTP calls).
	if (!IsPluginUiPrompt(req.prompt))
		return Error(String("Off-topic prompt: please describe an audio plugin UI"));

	// 3) Frame the prompt with plugin-UI tokens (preserve user intent).
	const String framed = FramePluginUiPrompt(req.prompt);

	// 4) Submit to the queue.
	const HttpRequest submit =
		BuildRequest(framed, req.width, req.height, req.quality, req.model,
					 req.referencePng, req.transparentBackground);
	auto sresp = http_.Execute(submit);
	if (!sresp.HasValue()) return Error(sresp.Error());

	const HttpResponse& sr = sresp.Value();
	if (sr.statusCode < 200 || sr.statusCode >= 300)
		return Error(String("Fal.ai HTTP " + std::to_string(sr.statusCode) +
						   ": " + sr.body.Std()));

	auto submitJson = Json::Parse(sr.body.Std());
	if (!submitJson.HasValue()) return Error(submitJson.Error());
	const Json& sj = submitJson.Value();

	// If the submit already returned a synchronous result (no queue), use it.
	const Json* syncImages = sj.Find(String("images"));
	std::string imageUrl;
	if (syncImages && syncImages->IsArray() && syncImages->Size() > 0) {
		const Json& f = syncImages->At(0);
		const Json* u = f.IsObject() ? f.Find(String("url")) : nullptr;
		if (!u || !u->IsString()) return Error(String("Fal.ai image response missing url"));
		imageUrl = u->AsString().Std();
	} else {
		// Async queue: poll status_url until COMPLETED, then read response_url.
		// Use these URLs EXACTLY as returned: Fal's queue URLs intentionally use
		// only the owner/app (e.g. /openai/gpt-image-2/requests/...), not the full
		// model id. Appending the variant path yields 405; the base path is correct.
		const Json* statusUrl = sj.Find(String("status_url"));
		const Json* respUrl = sj.Find(String("response_url"));
		if ((!statusUrl || !statusUrl->IsString()) &&
			(!respUrl || !respUrl->IsString()))
			return Error(String("Fal.ai submit returned no status/response url"));

		std::string statusUrlStr =
			statusUrl && statusUrl->IsString()
				? statusUrl->AsString().Std()
				: std::string();
		std::string respUrlStr =
			respUrl && respUrl->IsString()
				? respUrl->AsString().Std()
				: std::string();

		std::string completedResponse;
		bool haveResponse = false;
		std::string lastStatus;
		for (int poll = 0; poll < config_.maxPolls && !haveResponse; ++poll) {
			const String pollUrl = !statusUrlStr.empty()
									   ? String(statusUrlStr)
									   : String(""); // only response_url path below
			if (!pollUrl.Empty()) {
				auto pbody = GetBody(http_, pollUrl, config_.apiKey);
				if (!pbody.HasValue()) {
					// A freshly submitted request id can briefly 404 on the queue
					// host before it propagates. Treat that as "not ready yet" and
					// keep polling rather than failing the whole job.
					const std::string msg = pbody.Error().Message().Std();
					lastStatus = msg;
					if (msg.find("404") != std::string::npos ||
						msg.find("NOT_FOUND") != std::string::npos) {
						std::this_thread::sleep_for(std::chrono::milliseconds(1000));
						continue;
					}
					return Error(pbody.Error());
				}
				auto pj = Json::Parse(pbody.Value().Std());
				if (!pj.HasValue()) return Error(pj.Error());
				const Json* st = pj.Value().Find(String("status"));
				const std::string s = st && st->IsString() ? st->AsString().Std() : "";
				lastStatus = s;
				if (s == "COMPLETED") {
					// Prefer response_url if present, else this body is the result.
					if (!respUrlStr.empty()) {
						auto rb = GetBody(http_, String(respUrlStr), config_.apiKey);
						if (!rb.HasValue()) return Error(rb.Error());
						completedResponse = rb.Value().Std();
					} else {
						completedResponse = pbody.Value().Std();
					}
					haveResponse = true;
				} else if (s == "FAILED" || s == "ERROR") {
					return Error(String("Fal.ai queue job failed: " +
									   pbody.Value().Std()));
				}
			} else if (!respUrlStr.empty()) {
				auto rb = GetBody(http_, String(respUrlStr), config_.apiKey);
				if (!rb.HasValue()) return Error(rb.Error());
				completedResponse = rb.Value().Std();
				haveResponse = true;
			}
			// Wait before the next poll so the queue job has time to progress
			// (and a freshly submitted id has time to propagate on the host).
			if (!haveResponse && poll + 1 < config_.maxPolls)
				std::this_thread::sleep_for(std::chrono::milliseconds(1000));
		}
		if (!haveResponse)
			return Error(String("Fal.ai queue timed out before completion "
								"(last status: " +
								lastStatus + ")") );

		auto rj = Json::Parse(completedResponse);
		if (!rj.HasValue()) return Error(rj.Error());
		const Json* images = rj.Value().Find(String("images"));
		if (!images || !images->IsArray() || images->Size() == 0)
			return Error(String("Fal.ai response contained no images"));
		const Json& first = images->At(0);
		const Json* url = first.IsObject() ? first.Find(String("url")) : nullptr;
		if (!url || !url->IsString() || url->AsString().Empty())
			return Error(String("Fal.ai image response missing url"));
		imageUrl = url->AsString().Std();
	}

	// 5) Download the actual PNG bytes from the image URL.
	auto png = GetBody(http_, String(imageUrl), config_.apiKey);
	if (!png.HasValue()) return Error(png.Error());

	GenerationResult out;
	out.model = req.model.Empty() ? String(config_.modelId) : req.model;
	out.pngBytes = std::vector<u8>(png.Value().Std().begin(), png.Value().Std().end());
	return out;
}

Result<void> FalImageProvider::ValidateCredentials() {
	if (auto v = config_.Validate(); !v) return v;

	// A minimal request the endpoint will accept/reject based on the key alone.
	HttpRequest req;
	req.method = "POST";
	req.url = config_.baseUrl.Std() + "/" + config_.modelId.Std();
	req.headers.emplace_back(String("Authorization"),
							 String("Key " + config_.apiKey.Std()));
	req.headers.emplace_back(String("Content-Type"), String("application/json"));
	Json probe = Json::Object();
	probe.Set("prompt", Json(String("audio plugin front panel UI, knobs")));
	probe.Set("output_format", Json(String("png")));
	req.body = probe.Dump(false);

	auto resp = http_.Execute(req);
	if (!resp.HasValue()) return Error(resp.Error());
	const int sc = resp.Value().statusCode;
	if (sc == 401 || sc == 403)
		return Error(String("Fal.ai rejected the API key (auth failed)"));
	if (sc < 200 || sc >= 300)
		return Error(String("Fal.ai health check failed: HTTP " + std::to_string(sc)));
	return Ok();
}

} // namespace ae::ai