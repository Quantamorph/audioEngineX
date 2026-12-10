// M1.1 tests — basic types & strings. Returns non-zero on failure.
#include <ae/core/Core.h>

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestTypes() {
	static_assert(sizeof(ae::u8) == 1, "u8 size");
	static_assert(sizeof(ae::i32) == 4, "i32 size");
	static_assert(sizeof(ae::f32) == 4, "f32 size");
	static_assert(sizeof(ae::f64) == 8, "f64 size");
	Check(ae::kPi > 3.14 && ae::kPi < 3.15, "pi constant");
}

void TestStringBasics() {
	ae::String s("Hello");
	Check(s.Size() == 5, "size");
	Check(!s.Empty(), "not empty");
	Check(s == ae::String("Hello"), "equality");
	Check(s != ae::String("World"), "inequality");

	ae::String e;
	Check(e.Empty(), "default empty");
}

void TestTrimAndCase() {
	Check(ae::String("  hi  ").Trim() == ae::String("hi"), "trim spaces");
	Check(ae::String("\t\n x \r").Trim() == ae::String("x"), "trim whitespace");
	Check(ae::String("   ").Trim().Empty(), "trim all-space -> empty");
	Check(ae::String("MiXeD").ToLower() == ae::String("mixed"), "toLower");
}

void TestSplit() {
	auto parts = ae::String("a,b,c").Split(",");
	Check(parts.size() == 3, "split count");
	Check(parts[0] == ae::String("a"), "split[0]");
	Check(parts[1] == ae::String("b"), "split[1]");
	Check(parts[2] == ae::String("c"), "split[2]");

	auto none = ae::String("nodelim").Split(",");
	Check(none.size() == 1 && none[0] == ae::String("nodelim"), "split no delim");

	auto multi = ae::String("a::b::c").Split("::");
	Check(multi.size() == 3 && multi[1] == ae::String("b"), "split multi-char delim");
}

void TestStartsEnds() {
	Check(ae::String("foobar").StartsWith("foo"), "startsWith true");
	Check(!ae::String("foobar").StartsWith("bar"), "startsWith false");
	Check(ae::String("foobar").EndsWith("bar"), "endsWith true");
	Check(!ae::String("foobar").EndsWith("foo"), "endsWith false");
}

void TestConversions() {
	int iv = 0;
	Check(ae::ParseNumber("123", iv) && iv == 123, "parse int ok");
	Check(!ae::ParseNumber("notnum", iv), "parse int fail");

	double dv = 0.0;
	Check(ae::ParseNumber("3.5", dv) && dv > 3.4 && dv < 3.6, "parse double ok");

	Check(ae::ToString(42) == ae::String("42"), "toString int");
}

} // namespace

int main() {
	TestTypes();
	TestStringBasics();
	TestTrimAndCase();
	TestSplit();
	TestStartsEnds();
	TestConversions();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M1.1 tests passed\n");
	return 0;
}