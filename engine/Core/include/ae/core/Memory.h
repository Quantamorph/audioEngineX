#pragma once

// audioEngine Core - memory utilities.
//
// Small, purposeful facilities used across the SDK:
//   * AlignedAlloc / AlignedFree : portable aligned allocation.
//   * ScopeGuard                 : RAII cleanup (defer-until-scope-exit).
//   * Arena                      : bump allocator for short-lived, RT-friendly
//                                  batches (no per-object free; reset at once).
//
// These are building blocks, not a replacement for the allocator. The audio
// callback should avoid general heap allocation; Arena supports bounded,
// predictable allocation patterns when needed.

#include <ae/core/Export.h>
#include <ae/core/Types.h>

#include <cstdlib>
#include <memory>
#include <new>
#include <utility>

namespace ae {

// -- aligned allocation --
inline void* AlignedAlloc(usize size, usize alignment) noexcept {
#if defined(AE_PLATFORM_WINDOWS)
	return _aligned_malloc(size, alignment);
#else
	void* p = nullptr;
	if (posix_memalign(&p, alignment, size) != 0) return nullptr;
	return p;
#endif
}

inline void AlignedFree(void* p) noexcept {
#if defined(AE_PLATFORM_WINDOWS)
	_aligned_free(p);
#else
	std::free(p);
#endif
}

// RAII deleter for aligned allocations.
struct AlignedDeleter {
	void operator()(void* p) const noexcept { AlignedFree(p); }
};

// -- scope guard --
// Runs a callable on scope exit unless dismissed. Useful for cleanup on all
// return paths. Not RT-specific.
template <typename F>
class ScopeGuard {
public:
	explicit ScopeGuard(F f) noexcept : f_(std::move(f)) {}
	ScopeGuard(ScopeGuard&& o) noexcept : f_(std::move(o.f_)), active_(o.active_) {
		o.active_ = false;
	}
	~ScopeGuard() { if (active_) f_(); }

	ScopeGuard(const ScopeGuard&) = delete;
	ScopeGuard& operator=(const ScopeGuard&) = delete;

	void Dismiss() noexcept { active_ = false; }

private:
	F f_;
	bool active_ = true;
};

template <typename F>
ScopeGuard<F> MakeScopeGuard(F f) noexcept {
	return ScopeGuard<F>(std::move(f));
}

// -- arena (bump) allocator --
// Allocates from a caller-provided contiguous buffer. No individual frees;
// Reset() reclaims everything. Allocation is O(1) and does not call the OS.
// Suitable for bounded, predictable patterns (e.g. per-block scratch).
class AE_CORE_API Arena {
public:
	Arena() = default;
	Arena(void* buffer, usize size) noexcept { Reset(buffer, size); }

	void Reset(void* buffer, usize size) noexcept {
		base_ = static_cast<u8*>(buffer);
		size_ = size;
		offset_ = 0;
	}
	void Reset() noexcept { offset_ = 0; }

	// Returns nullptr if the request does not fit. Alignment must be power of 2.
	void* Allocate(usize size, usize alignment = alignof(std::max_align_t)) noexcept {
		if (base_ == nullptr) return nullptr;
		const auto baseAddr = reinterpret_cast<usize>(base_);
		const usize alignedAddr = AlignUp(baseAddr + offset_, alignment);
		const usize newOffset = alignedAddr - baseAddr + size;
		if (newOffset > size_) return nullptr;
		offset_ = newOffset;
		return reinterpret_cast<void*>(alignedAddr);
	}

	template <typename T, typename... Args>
	T* Create(Args&&... args) {
		void* mem = Allocate(sizeof(T), alignof(T));
		if (!mem) return nullptr;
		return new (mem) T(std::forward<Args>(args)...);
	}

	[[nodiscard]] usize Used() const noexcept { return offset_; }
	[[nodiscard]] usize Capacity() const noexcept { return size_; }
	[[nodiscard]] bool Empty() const noexcept { return offset_ == 0; }

private:
	static usize AlignUp(usize v, usize a) noexcept {
		return (v + (a - 1)) & ~(a - 1);
	}

	u8* base_ = nullptr;
	usize size_ = 0;
	usize offset_ = 0;
};

} // namespace ae