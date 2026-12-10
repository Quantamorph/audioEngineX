// M15.1 tests - Fal.ai image provider adapter (BYOK) over a fake IHttpClient.
//
// Covers: missing-key error, off-topic rejection (0 HTTP calls), valid prompt
// framing + request header/payload formatting, response parsing, credential
// validation, and an end-to-end GenerationSession run through the real
// AiPipeline + DefaultHeuristicDecomposer with the mocked HTTP seam. No network.
#include <ae/ai/AI.h>

#include <cstdio>
#include <cmath>
#include <string>
#include <vector>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

// Fake transport: records calls and serves a scripted multi-step queue flow.
// POST submit -> 202 {status_url,response_url}; GET status -> COMPLETED;
// GET response -> {images[0].url}; GET image url -> raw bytes.
class FakeHttp final : public ai::IHttpClient {
public:
	Result<ai::HttpResponse> Execute(const ai::HttpRequest& req) override {
		++calls;
		if (calls == 1) firstReq = req;
		lastReq = req;
		if (failTransport) return Error(String("connection refused"));

		ai::HttpResponse r;
		// Image download: any url containing "/image".
		if (req.method == "GET" && req.url.Std().find("/image") != std::string::npos) {
			r.statusCode = 200;
			r.body = imageBytes;
			return r;
		}
		// Poll status url.
		if (req.method == "GET" &&
			req.url.Std().find("/status") != std::string::npos) {
			r.statusCode = 200;
			r.body = String("{\"status\":\"COMPLETED\"}");
			return r;
		}
		// Response url (final result JSON).
		if (req.method == "GET" &&
			req.url.Std().find("/response") != std::string::npos) {
			r.statusCode = 200;
			r.body = String("{\"images\":[{\"url\":\"https://x/image.png\"}]}");
			return r;
		}
		// Submit POST (or any other) -> 202 with queue urls.
		r.statusCode = 202;
		r.body = String(
			"{\"status_url\":\"https://queue.fal.run/status/abc\","
			"\"response_url\":\"https://queue.fal.run/response/abc\"}");
		return r;
	}

	int calls = 0;
	bool failTransport = false;
	String imageBytes = "PNGDATA";
	ai::HttpRequest lastReq;
	ai::HttpRequest firstReq;
};

// Fake whose final result JSON has no images array.
class FailJsonHttp final : public ai::IHttpClient {
public:
	Result<ai::HttpResponse> Execute(const ai::HttpRequest& req) override {
		++calls;
		ai::HttpResponse r;
		if (req.method == "GET" && req.url.Std().find("/status") != std::string::npos) {
			r.statusCode = 200; r.body = String("{\"status\":\"COMPLETED\"}"); return r;
		}
		if (req.method == "GET" &&
			req.url.Std().find("/response") != std::string::npos) {
			r.statusCode = 200; r.body = String("{}"); return r; // no images
		}
		r.statusCode = 202;
		r.body = String(
			"{\"status_url\":\"https://queue.fal.run/status/abc\","
			"\"response_url\":\"https://queue.fal.run/response/abc\"}");
		return r;
	}
	int calls = 0;
};

// Fake that always returns HTTP 401 (auth failure).
class Status401Http final : public ai::IHttpClient {
public:
	Result<ai::HttpResponse> Execute(const ai::HttpRequest&) override {
		ai::HttpResponse r;
		r.statusCode = 401;
		r.body = String("unauthorized");
		return r;
	}
};

ai::FalProviderConfig MakeConfig() {
	ai::FalProviderConfig c;
	c.apiKey = "test-key-123";
	c.modelId = "openai/gpt-image-2";
	c.baseUrl = "https://queue.fal.run";
	c.timeoutMs = 5000;
	return c;
}

void TestMissingKey() {
	FakeHttp http;
	ai::FalProviderConfig cfg; // no apiKey
	ai::FalImageProvider prov(cfg, http);

	ai::GenerationRequest req;
	req.prompt = "a four-knob synth plugin UI";
	auto r = prov.Generate(req);
	Check(!r.HasValue(), "missing key fails");
	Check(http.calls == 0, "missing key makes 0 HTTP calls");
	if (!r) Check(r.Error().Message().Std().find("key") != std::string::npos,
				  "missing key error mentions key");

	// Malformed key (whitespace).
	ai::FalProviderConfig bad = MakeConfig();
	bad.apiKey = "has space";
	ai::FalImageProvider prov2(bad, http);
	auto r2 = prov2.Generate(req);
	Check(!r2.HasValue(), "malformed key fails");
	Check(http.calls == 0, "malformed key makes 0 HTTP calls");
}

void TestOffTopicRejection() {
	FakeHttp http;
	ai::FalImageProvider prov(MakeConfig(), http);

	ai::GenerationRequest req;
	req.prompt = "a majestic mountain landscape at sunset";
	auto r = prov.Generate(req);
	Check(!r.HasValue(), "off-topic prompt rejected");
	Check(http.calls == 0, "off-topic prompt makes 0 HTTP calls");
	if (!r)
		Check(r.Error().Message().Std().find("Off-topic") != std::string::npos,
			  "off-topic rejection message");
}

void TestGatekeeperAndFraming() {
	Check(ai::IsPluginUiPrompt("a glass reverb plugin"), "reverb plugin accepted");
	Check(ai::IsPluginUiPrompt("compressor with gain reduction meter"), "compressor accepted");
	Check(!ai::IsPluginUiPrompt("a forest in the morning fog"), "forest rejected");
	Check(!ai::IsPluginUiPrompt("portrait of a woman"), "portrait rejected");
	Check(!ai::IsPluginUiPrompt("chocolate pizza"), "food rejected");

	ae::String framed = ai::FramePluginUiPrompt("warm analog eq");
	const std::string f = framed.Std();
	Check(f.find("warm analog eq") == 0, "framing preserves original intent (prefix)");
	Check(f.find("knobs") != std::string::npos, "framing adds knobs token");
	Check(f.find("orthographic") != std::string::npos, "framing adds orthographic token");
}

void TestRequestFormatting() {
	FakeHttp http;
	ai::FalImageProvider prov(MakeConfig(), http);

	ai::GenerationRequest req;
	req.prompt = "a clean 6-knob synth panel";
	req.width = 1160;
	req.height = 538;
	req.quality = "high";
	auto r = prov.Generate(req);
	Check(r.HasValue(), "valid generate ok");

	// Header formatting (checked on the submit request = first call).
	const ai::HttpRequest& hr = http.firstReq;
	Check(hr.method == "POST", "method POST");
	Check(hr.url.Std().find("openai/gpt-image-2") != std::string::npos, "url has model id");

	bool authOk = false, ctypeOk = false;
	for (const auto& h : hr.headers) {
		if (h.first == "Authorization" && h.second == "Key test-key-123") authOk = true;
		if (h.first == "Content-Type" && h.second == "application/json") ctypeOk = true;
	}
	Check(authOk, "Authorization: Key <apiKey> header");
	Check(ctypeOk, "Content-Type: application/json header");

	// Payload formatting.
	auto parsed = ae::Json::Parse(hr.body.Std());
	Check(parsed.HasValue(), "payload is valid JSON");
	if (parsed) {
		const ae::Json* of = parsed.Value().Find(String("output_format"));
		Check(of && of->IsString() && of->AsString() == "png", "output_format=png");
		const ae::Json* pr = parsed.Value().Find(String("prompt"));
		Check(pr && pr->IsString(), "prompt present");
		Check(pr->AsString().Std().find("orthographic") != std::string::npos,
			  "payload prompt is framed");
		const ae::Json* is = parsed.Value().Find(String("image_size"));
		Check(is && is->IsObject(), "image_size object present");
		if (is && is->IsObject()) {
			const ae::Json* w = is->Find(String("width"));
			const ae::Json* h = is->Find(String("height"));
			Check(w && w->IsNumber() && h && h->IsNumber(),
				  "image_size width/height present");
			if (w && h && w->IsNumber() && h->IsNumber()) {
				const double ow = w->AsNumber();
				const double oh = h->AsNumber();
				// gpt-image-2 constraints: multiples of 16, within pixel budget.
				Check(ow >= 16.0 && ow <= 3840.0 && std::fmod(ow, 16.0) == 0.0,
					  "image_size.width is a multiple of 16 in range");
				Check(oh >= 16.0 && oh <= 3840.0 && std::fmod(oh, 16.0) == 0.0,
					  "image_size.height is a multiple of 16 in range");
				const double px = ow * oh;
				Check(px >= 655360.0 && px <= 8294400.0,
					  "image_size total pixels within model budget");
				// Aspect ratio preserved (~1160:538 ≈ 2.156).
				const double wantAr = 1160.0 / 538.0;
				Check(std::fabs((ow / oh) - wantAr) < 0.05,
					  "image_size preserves requested aspect ratio");
			}
		}
		const ae::Json* q = parsed.Value().Find(String("quality"));
		Check(q && q->IsString() && q->AsString() == "high",
			  "quality passed through to payload");
	}
}

void TestResponseParsing() {
	// Success extracts the downloaded image bytes (multi-step queue flow).
	{
		FakeHttp http;
		http.imageBytes = "PNGDATA";
		ai::FalImageProvider prov(MakeConfig(), http);
		ai::GenerationRequest req; req.prompt = "synth plugin ui";
		auto r = prov.Generate(req);
		Check(r.HasValue(), "parse success");
		Check(http.calls == 4, "queue flow makes 4 HTTP calls (submit/poll/result/image)");
		if (r) {
			std::string bytes(r.Value().pngBytes.begin(), r.Value().pngBytes.end());
			Check(bytes == "PNGDATA", "image bytes downloaded from url");
		}
	}
	// Non-2xx on submit.
	{
		FakeHttp http;
		http.failTransport = true;
		ai::FalImageProvider prov(MakeConfig(), http);
		ai::GenerationRequest req; req.prompt = "synth plugin ui";
		auto r = prov.Generate(req);
		Check(!r.HasValue(), "transport failure fails");
	}
	// No images array in the final result.
	{
		FailJsonHttp http;
		ai::FalImageProvider prov(MakeConfig(), http);
		ai::GenerationRequest req; req.prompt = "synth plugin ui";
		auto r = prov.Generate(req);
		Check(!r.HasValue(), "missing images in result fails");
	}
}

void TestValidateCredentials() {
	{
		FakeHttp http; // submit returns 202 -> accepted
		ai::FalImageProvider prov(MakeConfig(), http);
		Check(prov.ValidateCredentials().HasValue(), "valid creds ok");
	}
	{
		Status401Http http;
		ai::FalImageProvider prov(MakeConfig(), http);
		auto r = prov.ValidateCredentials();
		Check(!r.HasValue(), "401 fails validation");
	}
	{
		FakeHttp http;
		ai::FalProviderConfig cfg; // no key
		ai::FalImageProvider prov(cfg, http);
		Check(!prov.ValidateCredentials().HasValue(), "missing key fails validation");
		Check(http.calls == 0, "missing key validation makes 0 HTTP calls");
	}
}

void TestEndToEndSession() {
	FakeHttp http;
	http.imageBytes = "PNGDATA";
	ai::FalImageProvider provider(MakeConfig(), http);

	ai::DefaultHeuristicDecomposer dec;
	ai::DecomposeHint hint;
	hint.maxNodes = 4;
	ai::AiPipeline pipe(provider, dec, hint);
	pipe.SetDecoder([](const std::vector<u8>&) -> Result<gfx::Image> {
		gfx::Image img;
		img.Resize(200, 200);
		return img;
	});

	ai::GenerationSession s(pipe);
	auto id = s.Generate("a four-knob bass plugin UI", "openai/gpt-image-2");
	Check(id.HasValue() && id.Value() == 1, "session generate ok via Fal");
	Check(s.NumVariations() == 1, "one variation stored");
	Check(http.calls == 4, "queue flow makes 4 HTTP calls for valid prompt");
	const ai::Variation* v = s.VariationAt(0);
	if (v) {
		Check(v->tree.root.children.size() == 4, "session produced 4-widget AEUIS");
		std::string bytes(v->pngBytes.begin(), v->pngBytes.end());
		Check(bytes == "PNGDATA", "session retained provider PNG bytes");
	}

	// Off-topic through the session: rejected, no extra HTTP call.
	auto bad = s.Generate("a forest at dawn", "openai/gpt-image-2");
	Check(!bad.HasValue(), "session off-topic fails");
	Check(http.calls == 4, "off-topic session prompt makes no new HTTP call");
}

} // namespace

int main() {
	TestMissingKey();
	TestOffTopicRejection();
	TestGatekeeperAndFraming();
	TestRequestFormatting();
	TestResponseParsing();
	TestValidateCredentials();
	TestEndToEndSession();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M15.1 fal.ai provider tests passed\n");
	return 0;
}