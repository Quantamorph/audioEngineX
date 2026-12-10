#pragma once

#include <cstddef>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>

namespace ae {

/**
 * A vector-like container with inline storage for the first N elements.
 *
 * Avoids heap allocation while size() <= N, making it suitable for the
 * real-time audio thread. Spills to heap beyond N. Intentionally minimal.
 */
template <typename T, std::size_t N>
class SmallVector {
public:
	static_assert(N > 0, "SmallVector capacity N must be > 0");

	using value_type = T;
	using iterator = T*;
	using const_iterator = const T*;

	SmallVector() noexcept = default;

	SmallVector(std::initializer_list<T> init) {
		reserve(init.size());
		for (const auto& v : init)
			push_back(v);
	}

	SmallVector(const SmallVector& other) {
		reserve(other.size());
		for (std::size_t i = 0; i < other.size(); ++i)
			push_back(other[i]);
	}

	SmallVector(SmallVector&& other) noexcept { moveFrom(std::move(other)); }

	~SmallVector() { clear(); releaseHeap(); }

	SmallVector& operator=(const SmallVector& other) {
		if (this != &other) {
			clear();
			reserve(other.size());
			for (std::size_t i = 0; i < other.size(); ++i)
				push_back(other[i]);
		}
		return *this;
	}

	SmallVector& operator=(SmallVector&& other) noexcept {
		if (this != &other) {
			clear();
			releaseHeap();
			moveFrom(std::move(other));
		}
		return *this;
	}

	[[nodiscard]] T& operator[](std::size_t i) noexcept { return data()[i]; }
	[[nodiscard]] const T& operator[](std::size_t i) const noexcept { return data()[i]; }
	[[nodiscard]] T& back() noexcept { return data()[size_ - 1]; }
	[[nodiscard]] const T& back() const noexcept { return data()[size_ - 1]; }

	[[nodiscard]] T* data() noexcept { return heap_ != nullptr ? heap_ : inlinePtr(); }
	[[nodiscard]] const T* data() const noexcept { return heap_ != nullptr ? heap_ : inlinePtr(); }

	[[nodiscard]] std::size_t size() const noexcept { return size_; }
	[[nodiscard]] std::size_t capacity() const noexcept { return heap_ != nullptr ? cap_ : N; }
	[[nodiscard]] bool isEmpty() const noexcept { return size_ == 0; }

	void reserve(std::size_t n) {
		if (n <= capacity())
			return;
		grow(n);
	}

	void clear() noexcept {
		for (std::size_t i = 0; i < size_; ++i)
			data()[i].~T();
		size_ = 0;
	}

	void push_back(const T& v) {
		ensureRoom(1);
		new (data() + size_) T(v);
		++size_;
	}

	void push_back(T&& v) {
		ensureRoom(1);
		new (data() + size_) T(std::move(v));
		++size_;
	}

	template <typename... Args>
	T& emplace_back(Args&&... args) {
		ensureRoom(1);
		T* slot = data() + size_;
		new (slot) T(std::forward<Args>(args)...);
		++size_;
		return *slot;
	}

	void pop_back() {
		--size_;
		data()[size_].~T();
	}

	[[nodiscard]] iterator begin() noexcept { return data(); }
	[[nodiscard]] iterator end() noexcept { return data() + size_; }
	[[nodiscard]] const_iterator begin() const noexcept { return data(); }
	[[nodiscard]] const_iterator end() const noexcept { return data() + size_; }

private:
	[[nodiscard]] T* inlinePtr() noexcept { return reinterpret_cast<T*>(storage_); }
	[[nodiscard]] const T* inlinePtr() const noexcept { return reinterpret_cast<const T*>(storage_); }

	void ensureRoom(std::size_t extra) {
		const std::size_t needed = size_ + extra;
		if (needed <= capacity())
			return;
		std::size_t newCap = capacity() == 0 ? N : capacity();
		while (newCap < needed)
			newCap *= 2;
		grow(newCap);
	}

	void grow(std::size_t newCap) {
		T* newBuf = static_cast<T*>(::operator new[](newCap * sizeof(T)));
		for (std::size_t i = 0; i < size_; ++i)
			new (newBuf + i) T(std::move_if_noexcept(data()[i]));
		const std::size_t oldSize = size_;
		clear();
		releaseHeap();
		heap_ = newBuf;
		cap_ = newCap;
		size_ = oldSize;
	}

	void releaseHeap() noexcept {
		if (heap_ != nullptr) {
			::operator delete[](heap_);
			heap_ = nullptr;
			cap_ = N;
		}
	}

	void moveFrom(SmallVector&& other) noexcept {
		if (other.heap_ != nullptr) {
			heap_ = other.heap_;
			cap_ = other.cap_;
			size_ = other.size_;
			other.heap_ = nullptr;
			other.cap_ = N;
			other.size_ = 0;
		} else {
			for (std::size_t i = 0; i < other.size_; ++i)
				new (inlinePtr() + i) T(std::move(other[i]));
			size_ = other.size_;
			other.clear();
		}
	}

	alignas(T) unsigned char storage_[sizeof(T) * N];
	T* heap_ = nullptr;
	std::size_t cap_ = N;
	std::size_t size_ = 0;
};

} // namespace ae