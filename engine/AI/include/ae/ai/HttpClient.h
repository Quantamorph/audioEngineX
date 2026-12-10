#pragma once

// audioEngine AI - minimal HTTP client seam (M15.1, Fal.ai provider).
//
// The Fal.ai image provider needs to format a real REST request and parse the
// JSON response, but the engine must stay network-free and fully unit-testable.
// This header defines the SDK-independent seam so the adapter is exercised with a
// fake in tests and never hard-codes a transport:
//
//   * IHttpClient  - send one request, get one response (or an Error). Real impls
//                    wrap libcurl / WinHTTP / an SDK and are isolated in src; the
//                    engine and tests only see this interface.
//   * HttpRequest / HttpResponse - plain value types (method, url, headers, body).
//
// UI / setup-thread only; NOT real-time safe (may do network / allocate freely).

#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>

#include <utility>
#include <vector>

namespace ae::ai {

// One outbound HTTP request. `headers` is an ordered list of name/value pairs so
// tests can assert exact formatting (e.g. "Authorization: Key <apiKey>").
struct HttpRequest {
	String method = "GET";
	String url;
	std::vector<std::pair<String, String>> headers;
	String body; // request payload (JSON for POST)
};

// One inbound HTTP response. `statusCode` is the numeric HTTP status (200 = OK).
struct HttpResponse {
	int statusCode = 0;
	String body;
};

// Abstract transport. Implementations perform the actual I/O; the engine depends
// only on this interface, so the Fal.ai adapter is testable with a fake and the
// default build stays offline-safe. Implementations MUST NOT be called from the
// RT thread.
class AE_AI_API IHttpClient {
public:
	virtual ~IHttpClient() = default;

	// Execute the request and return the response, or an Error (transport-level
	// failure such as DNS/connection/timeout). A non-2xx status is still a
	// successful Result<HttpResponse> - the adapter inspects statusCode.
	[[nodiscard]] virtual Result<HttpResponse> Execute(const HttpRequest& req) = 0;
};

} // namespace ae::ai