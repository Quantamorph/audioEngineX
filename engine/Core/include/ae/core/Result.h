#pragma once

// audioEngine Core - Result type for recoverable, expected failures.
//
// Error-handling policy (hybrid):
//   * ae::Result<T>  -> recoverable / expected failures (I/O, parse, lookup).
//   * exceptions       -> programmer errors / precondition violations.
//
// Result is a discriminated union of a value (T) or an Error. It is intended
// for use across API boundaries where failure is a normal outcome. Header-only.

#include <ae/core/String.h>

#include <utility>

namespace ae {

/**
 * A lightweight error payload: a message plus an optional numeric code.
 * Code 0 means "unspecified". Construct with a message literal for brevity.
 */
class Error {
public:
	Error() = default;
	Error(String message) : message_(std::move(message)) {}
	Error(String message, int code) : message_(std::move(message)), code_(code) {}

	[[nodiscard]] const String& Message() const noexcept { return message_; }
	[[nodiscard]] int Code() const noexcept { return code_; }
	[[nodiscard]] bool IsSet() const noexcept { return !message_.Empty() || code_ != 0; }

	[[nodiscard]] String ToString() const {
		if (code_ != 0)
			return String("[" + std::to_string(code_) + "] " + message_.Std());
		return message_;
	}

private:
	String message_;
	int code_ = 0;
};

/**
 * Result<T, E = Error> - holds either a value or an error.
 *
 * Access:
 *   if (auto r = DoThing()) { use r.Value(); }
 *   else { log r.Error().Message(); }
 *
 * r.Value() on an error result is a precondition violation (asserts in debug).
 */
template <typename T, typename E = Error>
class Result {
public:
	Result(const T& value) : ok_(true), value_(value) {}
	Result(T&& value) : ok_(true), value_(std::move(value)) {}
	Result(const E& error) : ok_(false), error_(error) {}
	Result(E&& error) : ok_(false), error_(std::move(error)) {}

	[[nodiscard]] bool HasValue() const noexcept { return ok_; }
	[[nodiscard]] explicit operator bool() const noexcept { return ok_; }

	[[nodiscard]] T& Value() & { return value_; }
	[[nodiscard]] const T& Value() const& { return value_; }
	[[nodiscard]] T&& Value() && { return std::move(value_); }

	[[nodiscard]] E& Error() & { return error_; }
	[[nodiscard]] const E& Error() const& { return error_; }

	[[nodiscard]] T ValueOr(T fallback) const& { return ok_ ? value_ : std::move(fallback); }

private:
	bool ok_;
	T value_{};
	E error_{};
};

/**
 * Specialization for operations that only produce a success/failure signal
 * (no payload on success). Use Ok() / the error to build instances.
 */
template <typename E>
class Result<void, E> {
public:
	Result() : ok_(true) {}
	Result(const E& error) : ok_(false), error_(error) {}
	Result(E&& error) : ok_(false), error_(std::move(error)) {}

	[[nodiscard]] bool HasValue() const noexcept { return ok_; }
	[[nodiscard]] explicit operator bool() const noexcept { return ok_; }

	[[nodiscard]] E& Error() & { return error_; }
	[[nodiscard]] const E& Error() const& { return error_; }

private:
	bool ok_;
	E error_{};
};

// Convenience factory for void results.
inline Result<void> Ok() { return Result<void>(); }

} // namespace ae