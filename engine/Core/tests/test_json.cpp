// M7.1 tests - Json DOM parse/serialize round-trips. Returns non-zero on failure.
#include <ae/core/Json.h>
#include <ae/core/String.h>

#include <cmath>
#include <cstdio>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestScalars() {
	auto r = Json::Parse("true");
	Check(r && r.Value().IsBool() && r.Value().AsBool(), "parse true");
	r = Json::Parse("false");
	Check(r && r.Value().IsBool() && !r.Value().AsBool(), "parse false");
	r = Json::Parse("null");
	Check(r && r.Value().IsNull(), "parse null");
	r = Json::Parse("42");
	Check(r && r.Value().IsNumber() && r.Value().AsNumber() == 42.0, "parse int");
	r = Json::Parse("-3.5");
	Check(r && r.Value().IsNumber() && std::fabs(r.Value().AsNumber() + 3.5) < 1e-9, "parse neg");
	r = Json::Parse("1e3");
	Check(r && r.Value().IsNumber() && r.Value().AsNumber() == 1000.0, "parse exp");
	r = Json::Parse("\"hello\"");
	Check(r && r.Value().IsString() && r.Value().AsString() == "hello", "parse string");
}

void TestStringEscapes() {
	auto r = Json::Parse("\"a\\nb\\t\\\"c\\\\d\"");
	Check(r.HasValue(), "parse escapes ok");
	if (r) {
		const String& s = r.Value().AsString();
		Check(s == String("a\nb\t\"c\\d"), "escape decode");
	}
	// Round-trip: dump then re-parse yields same string.
	Json j(String("line1\nline2\t\"q\""));
	String dumped = j.Dump();
	auto r2 = Json::Parse(dumped.Std());
	Check(r2 && r2.Value().AsString() == j.AsString(), "string round-trip");
}

void TestArray() {
	auto r = Json::Parse("[1, 2, 3]");
	Check(r && r.Value().IsArray() && r.Value().Size() == 3, "parse array size");
	if (r) Check(r.Value().At(2).AsNumber() == 3.0, "array index");

	Json a = Json::Array();
	a.PushBack(Json(1));
	a.PushBack(Json("two"));
	a.PushBack(Json(true));
	Check(a.Dump() == String("[1,\"two\",true]"), "array dump compact");
}

void TestObject() {
	auto r = Json::Parse("{\"name\":\"Gain\",\"n\":2,\"ok\":true}");
	Check(r && r.Value().IsObject(), "parse object");
	if (r) {
		const Json* name = r.Value().Find("name");
		Check(name && name->AsString() == "Gain", "object field name");
		Check(r.Value().Find("n")->AsNumber() == 2.0, "object field n");
		Check(r.Value().Find("missing") == nullptr, "object missing field");
	}

	Json o = Json::Object();
	o.Set("b", Json(2));
	o.Set("a", Json(1));
	// Insertion order preserved.
	Check(o.Dump() == String("{\"b\":2,\"a\":1}"), "object insertion order");
	// Overwrite keeps position.
	o.Set("b", Json(9));
	Check(o.Dump() == String("{\"b\":9,\"a\":1}"), "object overwrite");
}

void TestNested() {
	const char* text = "{\"plugin\":{\"name\":\"Gain\",\"formats\":[\"vst3\",\"clap\"]}}";
	auto r = Json::Parse(text);
	Check(r.HasValue(), "nested parse");
	if (r) {
		const Json* formats = r.Value().Find("plugin")->Find("formats");
		Check(formats && formats->Size() == 2, "nested array");
		// Round-trip compact.
		auto r2 = Json::Parse(r.Value().Dump().Std());
		Check(r2 && r2.Value().Dump() == r.Value().Dump(), "nested round-trip");
	}
}

void TestPretty() {
	Json o = Json::Object();
	o.Set("a", Json(1));
	Json arr = Json::Array();
	arr.PushBack(Json(1));
	arr.PushBack(Json(2));
	o.Set("list", arr);
	String p = o.Dump(true);
	// Pretty contains newlines + indentation.
	Check(p.Std().find("\n") != std::string::npos, "pretty has newlines");
	Check(p.Std().find("    ") != std::string::npos, "pretty has indent");
	// Pretty still parses back to the same value.
	auto r = Json::Parse(p.Std());
	Check(r && r.Value().Dump() == o.Dump(), "pretty round-trip");
}

void TestErrors() {
	Check(!Json::Parse("{").HasValue(), "unterminated object fails");
	Check(!Json::Parse("[1,]").HasValue(), "trailing comma fails");
	Check(!Json::Parse("tru").HasValue(), "bad literal fails");
	Check(!Json::Parse("{}extra").HasValue(), "trailing data fails");
	Check(!Json::Parse("\"unterminated").HasValue(), "unterminated string fails");
	auto r = Json::Parse("{bad}");
	Check(!r && r.Error().Message().Size() > 0, "error has message");
}

void TestDepthLimit() {
	// Moderately nested input parses fine.
	std::string deep(100, '[');
	deep += std::string(100, ']');
	Check(Json::Parse(deep).HasValue(), "100-deep nesting parses");
	// Beyond the parser limit (256) it must fail cleanly, not crash.
	std::string tooDeep(300, '[');
	tooDeep += std::string(300, ']');
	Check(!Json::Parse(tooDeep).HasValue(), "300-deep nesting rejected");
	std::string deepObj;
	for (int i = 0; i < 300; ++i) deepObj += "{\"a\":";
	deepObj += "1";
	for (int i = 0; i < 300; ++i) deepObj += "}";
	Check(!Json::Parse(deepObj).HasValue(), "300-deep object nesting rejected");
}

} // namespace

int main() {
	TestScalars();
	TestStringEscapes();
	TestArray();
	TestObject();
	TestNested();
	TestPretty();
	TestErrors();
	TestDepthLimit();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M7.1 json tests passed\n");
	return 0;
}