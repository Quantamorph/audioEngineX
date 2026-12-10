// M1.4 tests - threading primitives. Returns non-zero on failure.
#include <ae/core/Core.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestSpinLock() {
	ae::SpinLock lock;
	int counter = 0;
	const int kIters = 100000;

	ae::Thread t1([&] {
		for (int i = 0; i < kIters; ++i) {
			ae::SpinLockGuard g(lock);
			++counter;
		}
	});
	ae::Thread t2([&] {
		for (int i = 0; i < kIters; ++i) {
			ae::SpinLockGuard g(lock);
			++counter;
		}
	});

	t1.Join();
	t2.Join();
	Check(counter == 2 * kIters, "spinlock increments are atomic");
}

void TestThreadStartJoin() {
	std::atomic<int> value{ 0 };
	ae::Thread t;
	Check(!t.Joinable(), "default thread not joinable");
	t.Start([&] { value.store(42); });
	Check(t.Joinable(), "thread joinable after start");
	t.Join();
	Check(value.load() == 42, "thread ran and joined");
	Check(!t.Joinable(), "not joinable after join");
}

void TestSemaphore() {
	ae::Semaphore sem(0);
	std::atomic<bool> ran{ false };

	ae::Thread t([&] {
		sem.Acquire();
		ran.store(true);
	});

	// Give the thread a moment to block on Acquire.
	std::this_thread::sleep_for(std::chrono::milliseconds(20));
	Check(!ran.load(), "semaphore blocks until release");
	sem.Release();
	t.Join();
	Check(ran.load(), "semaphore released and thread ran");
}

void TestSemaphoreTryAcquire() {
	ae::Semaphore sem(1);
	Check(sem.TryAcquire(), "tryAcquire succeeds when count>0");
	Check(!sem.TryAcquire(), "tryAcquire fails when count==0");
	sem.Release();
	Check(sem.TryAcquire(), "tryAcquire succeeds after release");
}

void TestHardwareConcurrency() {
	// Just ensure the call is valid and non-crashing.
	unsigned hc = ae::Thread::HardwareConcurrency();
	Check(hc >= 1, "hardware concurrency >= 1");
}

} // namespace

int main() {
	TestSpinLock();
	TestThreadStartJoin();
	TestSemaphore();
	TestSemaphoreTryAcquire();
	TestHardwareConcurrency();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M1.4 tests passed\n");
	return 0;
}