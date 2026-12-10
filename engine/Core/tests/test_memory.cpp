// M1.6 tests - memory utilities. Returns non-zero on failure.
#include <ae/core/Core.h>

#include <cstdio>
#include <cstdint>

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestAlignedAlloc() {
	const std::size_t align = 64;
	void* p = ae::AlignedAlloc(128, align);
	Check(p != nullptr, "aligned alloc returns non-null");
	if (p) {
		Check((reinterpret_cast<std::uintptr_t>(p) % align) == 0,
			  "aligned alloc is aligned");
		ae::AlignedFree(p);
	}
}

void TestScopeGuard() {
	int count = 0;
	{
		auto g = ae::MakeScopeGuard([&] { ++count; });
		Check(count == 0, "scope guard not yet run");
	}
	Check(count == 1, "scope guard ran on exit");

	// Dismiss prevents execution.
	int count2 = 0;
	{
		auto g = ae::MakeScopeGuard([&] { ++count2; });
		g.Dismiss();
	}
	Check(count2 == 0, "scope guard dismissed");
}

void TestArena() {
	std::uint8_t buffer[256];
	ae::Arena arena(buffer, sizeof(buffer));
	Check(arena.Empty(), "arena starts empty");
	Check(arena.Capacity() == 256, "arena capacity");

	void* a = arena.Allocate(32);
	Check(a != nullptr, "arena alloc 32");
	Check(arena.Used() == 32, "arena used 32");

	void* b = arena.Allocate(64, 64); // aligned to 64
	Check(b != nullptr, "arena aligned alloc");
	Check((reinterpret_cast<std::uintptr_t>(b) % 64) == 0, "arena aligned ptr");

	arena.Reset();
	Check(arena.Empty(), "arena reset empty");

	// Overflow returns nullptr.
	void* big = arena.Allocate(1000);
	Check(big == nullptr, "arena overflow returns null");
}

void TestArenaCreate() {
	struct Point { int x, y; Point(int a, int b) : x(a), y(b) {} };
	std::uint8_t buffer[128];
	ae::Arena arena(buffer, sizeof(buffer));
	Point* pt = arena.Create<Point>(3, 4);
	Check(pt != nullptr, "arena create non-null");
	if (pt) {
		Check(pt->x == 3 && pt->y == 4, "arena create values");
		pt->~Point();
	}
}

} // namespace

int main() {
	TestAlignedAlloc();
	TestScopeGuard();
	TestArena();
	TestArenaCreate();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M1.6 tests passed\n");
	return 0;
}