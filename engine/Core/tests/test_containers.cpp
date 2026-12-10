// M1.2 tests - containers (Array, SmallVector). Returns non-zero on failure.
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

void TestArrayBasics() {
	ae::Array<int> a;
	Check(a.isEmpty(), "array default empty");
	Check(a.size() == 0, "array default size 0");

	a.push_back(10);
	a.push_back(20);
	a.push_back(30);
	Check(a.size() == 3, "array size after push");
	Check(a[0] == 10 && a[1] == 20 && a[2] == 30, "array indexing");
	Check(a.front() == 10, "array front");
	Check(a.back() == 30, "array back");

	a.pop_back();
	Check(a.size() == 2 && a.back() == 20, "array pop_back");

	a.insert(1, 99);
	Check(a.size() == 3 && a[1] == 99, "array insert");

	a.erase(1);
	Check(a.size() == 2 && a[1] == 20, "array erase");
}

void TestArraySearchAndRemove() {
	ae::Array<int> a{ 1, 2, 3, 2, 1 };
	Check(a.indexOf(3) == 2, "array indexOf middle");
	Check(a.indexOf(2) == 1, "array indexOf first");
	Check(a.indexOf(42) == -1, "array indexOf missing");
	Check(a.contains(3), "array contains true");
	Check(!a.contains(42), "array contains false");

	a.removeAll(2);
	Check(a.size() == 3, "array removeAll size");
	Check(a.indexOf(2) == -1, "array removeAll removed all");
}

void TestArrayIterationAndCopy() {
	ae::Array<int> a{ 1, 2, 3 };
	int sum = 0;
	for (int v : a)
		sum += v;
	Check(sum == 6, "array range-for sum");

	ae::Array<int> b = a; // copy
	b.push_back(4);
	Check(a.size() == 3, "array copy independent (orig)");
	Check(b.size() == 4, "array copy independent (copy)");

	ae::Array<int> c = std::move(b); // move
	Check(c.size() == 4, "array move size");
}

void TestArrayEmplaceAndClear() {
	ae::Array<std::string> a;
	a.emplace_back(3, 'x');
	Check(a.size() == 1 && a[0] == "xxx", "array emplace_back");

	a.clear();
	Check(a.isEmpty(), "array clear");
}

void TestSmallVectorInline() {
	ae::SmallVector<int, 4> sv;
	Check(sv.isEmpty(), "sv default empty");
	Check(sv.capacity() == 4, "sv inline capacity");

	sv.push_back(1);
	sv.push_back(2);
	sv.push_back(3);
	Check(sv.size() == 3, "sv size");
	Check(sv[0] == 1 && sv[2] == 3, "sv indexing");
	Check(sv.back() == 3, "sv back");

	// Still inline (no heap) at 4 elements.
	sv.push_back(4);
	Check(sv.size() == 4 && sv.capacity() == 4, "sv full inline");

	sv.pop_back();
	Check(sv.size() == 3 && sv.back() == 3, "sv pop_back");
}

void TestSmallVectorSpill() {
	ae::SmallVector<int, 2> sv;
	sv.push_back(1);
	sv.push_back(2);
	Check(sv.capacity() == 2, "sv spill before");
	sv.push_back(3); // forces heap
	Check(sv.size() == 3, "sv spill size");
	Check(sv.capacity() >= 3, "sv spill capacity grew");
	Check(sv[0] == 1 && sv[1] == 2 && sv[2] == 3, "sv spill data preserved");
}

void TestSmallVectorNontrivial() {
	ae::SmallVector<std::string, 2> sv;
	sv.push_back("a");
	sv.push_back("bb");
	sv.push_back("ccc"); // spill with non-trivial type
	Check(sv.size() == 3, "sv string size");
	Check(sv[0] == "a" && sv[1] == "bb" && sv[2] == "ccc", "sv string data");

	sv.clear();
	Check(sv.isEmpty(), "sv string clear");
}

void TestSmallVectorCopyMove() {
	ae::SmallVector<int, 4> a{ 1, 2, 3 };
	ae::SmallVector<int, 4> b = a; // copy
	b.push_back(4);
	Check(a.size() == 3, "sv copy independent (orig)");
	Check(b.size() == 4, "sv copy independent (copy)");

	ae::SmallVector<int, 4> c = std::move(b); // move (inline)
	Check(c.size() == 4, "sv move size");
	Check(c[3] == 4, "sv move data");

	int sum = 0;
	for (int v : c)
		sum += v;
	Check(sum == 10, "sv range-for sum");
}

} // namespace

int main() {
	TestArrayBasics();
	TestArraySearchAndRemove();
	TestArrayIterationAndCopy();
	TestArrayEmplaceAndClear();
	TestSmallVectorInline();
	TestSmallVectorSpill();
	TestSmallVectorNontrivial();
	TestSmallVectorCopyMove();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M1.2 tests passed\n");
	return 0;
}