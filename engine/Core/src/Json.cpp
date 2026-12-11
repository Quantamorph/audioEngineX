// audioEngine Core - Json implementation (parser + serializer).

#include <ae/core/Json.h>
#include <ae/core/Result.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ae {

namespace {

void AppendEscaped(String& out, const String& s) {
	out.Append("\"");
	for (char c : s.Std()) {
		switch (c) {
			case '"': out.Append("\\\""); break;
			case '\\': out.Append("\\\\"); break;
			case '\b': out.Append("\\b"); break;
			case '\f': out.Append("\\f"); break;
			case '\n': out.Append("\\n"); break;
			case '\r': out.Append("\\r"); break;
			case '\t': out.Append("\\t"); break;
			default:
				if (static_cast<unsigned char>(c) < 0x20) {
					char buf[8];
					std::snprintf(buf, sizeof(buf), "\\u%04x", c & 0xFF);
					out.Append(buf);
				} else {
					out.Append(std::string_view(&c, 1));
				}
		}
	}
	out.Append("\"");
}

void DumpTo(const Json& j, String& out, bool pretty, int depth) {
	switch (j.GetType()) {
		case Json::Type::Null: out.Append("null"); break;
		case Json::Type::Bool: out.Append(j.AsBool() ? "true" : "false"); break;
		case Json::Type::Number: {
			double n = j.AsNumber();
			if (std::isfinite(n) && n == std::floor(n) && std::fabs(n) < 1e15) {
				char buf[32];
				std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(n));
				out.Append(buf);
			} else {
				char buf[40];
				std::snprintf(buf, sizeof(buf), "%.17g", n);
				out.Append(buf);
			}
			break;
		}
		case Json::Type::String: AppendEscaped(out, j.AsString()); break;
		case Json::Type::Array: {
			out.Append("[");
			const usize n = j.Size();
			for (usize i = 0; i < n; ++i) {
				if (i) out.Append(",");
				if (pretty) { out.Append("\n"); out.Append(std::string(usize(depth + 1) * 4, ' ')); }
				DumpTo(j.At(i), out, pretty, depth + 1);
			}
			if (pretty && n) { out.Append("\n"); out.Append(std::string(usize(depth) * 4, ' ')); }
			out.Append("]");
			break;
		}
		case Json::Type::Object: {
			out.Append("{");
			const auto& m = j.Members();
			for (usize i = 0; i < m.size(); ++i) {
				if (i) out.Append(",");
				if (pretty) { out.Append("\n"); out.Append(std::string(usize(depth + 1) * 4, ' ')); }
				AppendEscaped(out, m[i].first);
				out.Append(pretty ? ": " : ":");
				DumpTo(m[i].second, out, pretty, depth + 1);
			}
			if (pretty && !m.empty()) { out.Append("\n"); out.Append(std::string(usize(depth) * 4, ' ')); }
			out.Append("}");
			break;
		}
	}
}

class Parser {
public:
	explicit Parser(std::string_view text) : s_(text) {}

	Result<Json> ParseDocument() {
		SkipWs();
		auto r = ParseValue();
		if (!r) return r;
		SkipWs();
		if (pos_ != s_.size())
			return Error(String("unexpected trailing data at offset " + std::to_string(pos_)));
		return r;
	}

private:
	[[noreturn]] void Fail(const char* msg) {
		throw Error(String(std::string(msg) + " at offset " + std::to_string(pos_)));
	}

	void SkipWs() {
		while (pos_ < s_.size()) {
			char c = s_[pos_];
			if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++pos_;
			else break;
		}
	}

	char Peek() {
		if (pos_ >= s_.size()) Fail("unexpected end of input");
		return s_[pos_];
	}

	Result<Json> ParseValue() {
		// Bound recursion: hostile input like "[[[[..." must fail cleanly
		// instead of overflowing the stack (found by the fuzz harness).
		if (++depth_ > kMaxDepth) Fail("maximum nesting depth exceeded");
		struct Guard { int& d; ~Guard() { --d; } } guard{depth_};
		try {
			SkipWs();
			char c = Peek();
			switch (c) {
				case '{': return ParseObject();
				case '[': return ParseArray();
				case '"': return Json(ParseString());
				case 't': case 'f': return ParseBool();
				case 'n': return ParseNull();
				default: return ParseNumber();
			}
		} catch (const Error& e) {
			return e;
		}
	}

	Json ParseObject() {
		Json obj = Json::Object();
		++pos_; // {
		SkipWs();
		if (Peek() == '}') { ++pos_; return obj; }
		while (true) {
			SkipWs();
			if (Peek() != '"') Fail("expected object key string");
			String key = ParseString();
			SkipWs();
			if (Peek() != ':') Fail("expected ':'");
			++pos_;
			auto v = ParseValue();
			if (!v) throw v.Error();
			obj.Set(std::move(key), std::move(v.Value()));
			SkipWs();
			char c = Peek();
			if (c == ',') { ++pos_; continue; }
			if (c == '}') { ++pos_; break; }
			Fail("expected ',' or '}'");
		}
		return obj;
	}

	Json ParseArray() {
		Json arr = Json::Array();
		++pos_; // [
		SkipWs();
		if (Peek() == ']') { ++pos_; return arr; }
		while (true) {
			auto v = ParseValue();
			if (!v) throw v.Error();
			arr.PushBack(std::move(v.Value()));
			SkipWs();
			char c = Peek();
			if (c == ',') { ++pos_; continue; }
			if (c == ']') { ++pos_; break; }
			Fail("expected ',' or ']'");
		}
		return arr;
	}

	String ParseString() {
		++pos_; // opening quote
		String out;
		while (true) {
			if (pos_ >= s_.size()) Fail("unterminated string");
			char c = s_[pos_++];
			if (c == '"') break;
			if (c == '\\') {
				if (pos_ >= s_.size()) Fail("unterminated escape");
				char e = s_[pos_++];
				switch (e) {
					case '"': out.Append("\""); break;
					case '\\': out.Append("\\"); break;
					case '/': out.Append("/"); break;
					case 'b': out.Append("\b"); break;
					case 'f': out.Append("\f"); break;
					case 'n': out.Append("\n"); break;
					case 'r': out.Append("\r"); break;
					case 't': out.Append("\t"); break;
					case 'u': {
						if (pos_ + 4 > s_.size()) Fail("bad \\u escape");
						unsigned code = 0;
						for (int i = 0; i < 4; ++i) {
							char h = s_[pos_++];
							code <<= 4;
							if (h >= '0' && h <= '9') code |= unsigned(h - '0');
							else if (h >= 'a' && h <= 'f') code |= unsigned(h - 'a' + 10);
							else if (h >= 'A' && h <= 'F') code |= unsigned(h - 'A' + 10);
							else Fail("bad hex in \\u escape");
						}
						// Encode code point as UTF-8 (BMP only; no surrogate pairs).
							if (code < 0x80) {
								char b0 = static_cast<char>(code);
								out.Append(std::string_view(&b0, 1));
							} else if (code < 0x800) {
							char b0 = char(0xC0 | (code >> 6));
							char b1 = char(0x80 | (code & 0x3F));
							out.Append(std::string_view(&b0, 1)); out.Append(std::string_view(&b1, 1));
						} else {
							char b0 = char(0xE0 | (code >> 12));
							char b1 = char(0x80 | ((code >> 6) & 0x3F));
							char b2 = char(0x80 | (code & 0x3F));
							out.Append(std::string_view(&b0, 1));
							out.Append(std::string_view(&b1, 1));
							out.Append(std::string_view(&b2, 1));
						}
						break;
					}
					default: Fail("invalid escape");
				}
			} else {
				out.Append(std::string_view(&c, 1));
			}
		}
		return out;
	}

	Json ParseBool() {
		if (s_.substr(pos_, 4) == "true") { pos_ += 4; return Json(true); }
		if (s_.substr(pos_, 5) == "false") { pos_ += 5; return Json(false); }
		Fail("invalid literal");
	}

	Json ParseNull() {
		if (s_.substr(pos_, 4) == "null") { pos_ += 4; return Json(); }
		Fail("invalid literal");
	}

	Json ParseNumber() {
		usize start = pos_;
		if (pos_ < s_.size() && (s_[pos_] == '-' )) ++pos_;
		while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) || s_[pos_] == '.' ||
									s_[pos_] == 'e' || s_[pos_] == 'E' || s_[pos_] == '+' || s_[pos_] == '-'))
			++pos_;
		if (pos_ == start) Fail("invalid value");
		std::string tok(s_.substr(start, pos_ - start));
		char* end = nullptr;
		double v = std::strtod(tok.c_str(), &end);
		if (end != tok.c_str() + tok.size()) Fail("invalid number");
		return Json(v);
	}

	static constexpr int kMaxDepth = 256;

	std::string_view s_;
	usize pos_ = 0;
	int depth_ = 0;
};

} // namespace

void Json::PushBack(Json v) { arr_.push_back(std::move(v)); }

void Json::Set(String key, Json v) {
	for (auto& m : obj_) {
		if (m.first == key) { m.second = std::move(v); return; }
	}
	obj_.emplace_back(std::move(key), std::move(v));
}

const Json* Json::Find(const String& key) const noexcept {
	for (const auto& m : obj_)
		if (m.first == key) return &m.second;
	return nullptr;
}

String Json::Dump(bool pretty) const {
	String out;
	DumpTo(*this, out, pretty, 0);
	return out;
}

Result<Json> Json::Parse(std::string_view text) {
	Parser p(text);
	return p.ParseDocument();
}

} // namespace ae