#pragma once

// audioEngine Core - minimal JSON value model + parser/serializer.
//
// Json is a small, dependency-free DOM for the .aeproj project file (M7) and
// any other structured text the SDK needs. It supports the full JSON grammar:
// null / bool / number (double) / string / array / object. Objects preserve
// insertion order (vector of key/value pairs) so serialized output is stable
// and diff-friendly. Parsing is strict (RFC 8259); serialization is compact by
// default with an optional pretty mode.
//
// Header declares the API; the implementation lives in src/Json.cpp so the
// module keeps a uniform static/shared export surface.

#include <ae/core/Export.h>
#include <ae/core/Result.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>

#include <utility>
#include <vector>

namespace ae {

class AE_CORE_API Json {
public:
	enum class Type : u8 { Null, Bool, Number, String, Array, Object };

	Json() : type_(Type::Null) {}
	Json(std::nullptr_t) : type_(Type::Null) {}
	Json(bool b) : type_(Type::Bool), bool_(b) {}
	Json(double n) : type_(Type::Number), num_(n) {}
	Json(int n) : type_(Type::Number), num_(static_cast<double>(n)) {}
	Json(const char* s) : type_(Type::String), str_(s) {}
	Json(String s) : type_(Type::String), str_(std::move(s)) {}

	static Json Array() { Json j; j.type_ = Type::Array; return j; }
	static Json Object() { Json j; j.type_ = Type::Object; return j; }

	[[nodiscard]] Type GetType() const noexcept { return type_; }
	[[nodiscard]] bool IsNull() const noexcept { return type_ == Type::Null; }
	[[nodiscard]] bool IsBool() const noexcept { return type_ == Type::Bool; }
	[[nodiscard]] bool IsNumber() const noexcept { return type_ == Type::Number; }
	[[nodiscard]] bool IsString() const noexcept { return type_ == Type::String; }
	[[nodiscard]] bool IsArray() const noexcept { return type_ == Type::Array; }
	[[nodiscard]] bool IsObject() const noexcept { return type_ == Type::Object; }

	// Scalar accessors. Calling on the wrong type is a precondition violation
	// (asserts in debug); use the Is*() guards or the Checked* helpers.
	[[nodiscard]] bool AsBool() const noexcept { return bool_; }
	[[nodiscard]] double AsNumber() const noexcept { return num_; }
	[[nodiscard]] const String& AsString() const noexcept { return str_; }

	// Array operations (valid only when IsArray()).
	void PushBack(Json v);
	[[nodiscard]] usize Size() const noexcept { return arr_.size(); }
	[[nodiscard]] const Json& At(usize i) const noexcept { return arr_[i]; }

	// Object operations (valid only when IsObject()).
	void Set(String key, Json v);
	[[nodiscard]] const Json* Find(const String& key) const noexcept;
	[[nodiscard]] const std::vector<std::pair<String, Json>>& Members() const noexcept {
		return obj_;
	}

	// Serialize. pretty=true uses 4-space indentation + newlines.
	[[nodiscard]] String Dump(bool pretty = false) const;

	// Parse strict JSON. On failure returns an Error result describing the
	// byte offset of the first problem.
	[[nodiscard]] static Result<Json> Parse(std::string_view text);

private:
	Type type_;
	bool bool_ = false;
	double num_ = 0.0;
	String str_;
	std::vector<Json> arr_;
	std::vector<std::pair<String, Json>> obj_;
};

} // namespace ae