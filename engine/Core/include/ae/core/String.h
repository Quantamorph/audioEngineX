#pragma once

// audioEngine Core — string utilities.
// ae::String is a thin, purpose-built wrapper over std::string adding only the
// helpers the SDK actually needs. Header-only.
#include <ae/core/Export.h>
#include <ae/core/Types.h>

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace ae {

class AE_CORE_API String {
public:
	String() = default;
	String(std::string_view sv) : data_(sv) {}
	String(const char* s) : data_(s ? s : "") {}
	String(const std::string& s) : data_(s) {}

	const std::string& Std() const { return data_; }
	std::string& Std() { return data_; }
	const char* CStr() const { return data_.c_str(); }
	usize Size() const { return data_.size(); }
	bool Empty() const { return data_.empty(); }

	void Append(std::string_view sv) { data_.append(sv); }
	void Clear() { data_.clear(); }
	void Reserve(usize n) { data_.reserve(n); }

	String ToLower() const {
		std::string out = data_;
		std::transform(out.begin(), out.end(), out.begin(),
					   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return String(std::move(out));
	}

	String Trim() const {
		const auto notSpace = [](unsigned char c) { return !std::isspace(c); };
		auto b = std::find_if(data_.begin(), data_.end(), notSpace);
		auto e = std::find_if(data_.rbegin(), data_.rend(), notSpace).base();
		if (b >= e) return String();
		return String(std::string(b, e));
	}

	bool StartsWith(std::string_view prefix) const { return StartsWithImpl(prefix); }
	bool EndsWith(std::string_view suffix) const {
		return suffix.size() <= data_.size() &&
			   data_.compare(data_.size() - suffix.size(), suffix.size(), suffix) == 0;
	}

	std::vector<String> Split(std::string_view delim) const {
		std::vector<String> out;
		if (delim.empty()) { out.emplace_back(*this); return out; }
		usize start = 0;
		while (true) {
			const usize pos = data_.find(delim, start);
			if (pos == std::string::npos) { out.emplace_back(std::string_view(data_).substr(start)); break; }
			out.emplace_back(std::string_view(data_).substr(start, pos - start));
			start = pos + delim.size();
		}
		return out;
	}

	bool operator==(const String& o) const { return data_ == o.data_; }
	bool operator!=(const String& o) const { return !(*this == o); }

private:
	bool StartsWithImpl(std::string_view prefix) const {
		return prefix.size() <= data_.size() &&
			   data_.compare(0, prefix.size(), prefix) == 0;
	}
	std::string data_;
};

// Numeric conversion helpers (header-only). Return false on parse failure.
template <typename T>
inline bool ParseNumber(std::string_view sv, T& out) {
	std::istringstream is{ std::string(sv) };
	T value{};
	is >> value;
	if (!is.fail()) { out = value; return true; }
	return false;
}

template <typename T>
inline String ToString(const T& value) {
	std::ostringstream os;
	os << value;
	return String(os.str());
}

inline std::vector<String> Split(const String& s, std::string_view delim) {
	return s.Split(delim);
}
inline bool StartsWith(const String& s, std::string_view prefix) { return s.StartsWith(prefix); }

} // namespace ae