#pragma once

// audioEngine Core - threading primitives.
//
// Thin, cross-platform wrappers over the C++ standard threading facilities.
// Design goals:
//   * Predictable, low-overhead primitives for both control and (limited) RT use.
//   * No hidden allocations on the hot path beyond what std provides.
//   * RT guidance: prefer SpinLock / atomics on the audio thread; avoid Mutex
//     and blocking waits in the audio callback.
//
// This is NOT a full RT-priority abstraction; platform-specific scheduling is
// layered on top in later milestones. The primitives here are portable.

#include <ae/core/Export.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

namespace ae {

// A cooperative spin lock. Suitable for very short critical sections (RT).
// Do NOT hold across blocking operations.
class AE_CORE_API SpinLock {
public:
	void lock() noexcept {
		while (flag_.exchange(1, std::memory_order_acquire)) {
			// spin; optionally yield on some platforms
			while (flag_.load(std::memory_order_relaxed))
				;
		}
	}
	void unlock() noexcept { flag_.store(0, std::memory_order_release); }
	bool try_lock() noexcept {
		return !flag_.exchange(1, std::memory_order_acquire);
	}

private:
	std::atomic<int> flag_{ 0 };
};

// RAII lock guard for SpinLock.
class AE_CORE_API SpinLockGuard {
public:
	explicit SpinLockGuard(SpinLock& l) noexcept : lock_(l) { lock_.lock(); }
	~SpinLockGuard() { lock_.unlock(); }
	SpinLockGuard(const SpinLockGuard&) = delete;
	SpinLockGuard& operator=(const SpinLockGuard&) = delete;

private:
	SpinLock& lock_;
};

// A joinable std::thread wrapper with a convenient factory.
class AE_CORE_API Thread {
public:
	Thread() noexcept = default;
	explicit Thread(std::function<void()> fn) : thread_(std::move(fn)) {}
	Thread(Thread&&) noexcept = default;
	Thread& operator=(Thread&&) noexcept = default;
	~Thread() { Join(); }

	// Start running fn on a new thread.
	void Start(std::function<void()> fn) {
		Join();
		thread_ = std::thread(std::move(fn));
	}

	bool Joinable() const { return thread_.joinable(); }
	void Join() { if (thread_.joinable()) thread_.join(); }
	void Detach() { if (thread_.joinable()) thread_.detach(); }
	std::thread::id Id() const { return thread_.get_id(); }

	// Hardware concurrency hint.
	static unsigned HardwareConcurrency() noexcept {
		return std::thread::hardware_concurrency();
	}

private:
	std::thread thread_;
};

// A simple counting semaphore built on mutex + condition_variable.
// Not intended for RT use (use atomics/SpinLock there).
class AE_CORE_API Semaphore {
public:
	explicit Semaphore(int count = 0) : count_(count) {}

	void Release(int n = 1) {
		{
			std::lock_guard<std::mutex> lk(m_);
			count_ += n;
		}
		cv_.notify_all();
	}

	void Acquire() {
		std::unique_lock<std::mutex> lk(m_);
		cv_.wait(lk, [this] { return count_ > 0; });
		--count_;
	}

	bool TryAcquire() {
		std::lock_guard<std::mutex> lk(m_);
		if (count_ <= 0) return false;
		--count_;
		return true;
	}

private:
	std::mutex m_;
	std::condition_variable cv_;
	int count_;
};

// Generic mutex alias (std::mutex) and lock guard alias for SDK ergonomics.
using Mutex = std::mutex;
template <typename M> using LockGuard = std::lock_guard<M>;
template <typename M> using UniqueLock = std::unique_lock<M>;

} // namespace ae