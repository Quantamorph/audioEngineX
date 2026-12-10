#pragma once

#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

namespace ae {

/**
 * Dynamic array of values — audioEngine's general-purpose sequence container.
 *
 * Value semantics (copyable, movable). Backed by std::vector; this type exists
 * to give the SDK a stable, documented API surface we control, plus ae-style
 * ergonomics. Not intended for the real-time audio thread (use SmallVector).
 */
template <typename T>
class Array {
public:
	using value_type = T;
	using iterator = typename std::vector<T>::iterator;
	using const_iterator = typename std::vector<T>::const_iterator;

	Array() = default;
	Array(std::initializer_list<T> init) : data_(init) {}
	Array(const Array&) = default;
	Array(Array&&) noexcept = default;
	~Array() = default;

	Array& operator=(const Array&) = default;
	Array& operator=(Array&&) noexcept = default;

	// -- element access --
	[[nodiscard]] T& operator[](std::size_t i) noexcept { return data_[i]; }
	[[nodiscard]] const T& operator[](std::size_t i) const noexcept { return data_[i]; }
	[[nodiscard]] T& front() noexcept { return data_.front(); }
	[[nodiscard]] const T& front() const noexcept { return data_.front(); }
	[[nodiscard]] T& back() noexcept { return data_.back(); }
	[[nodiscard]] const T& back() const noexcept { return data_.back(); }
	[[nodiscard]] T* data() noexcept { return data_.data(); }
	[[nodiscard]] const T* data() const noexcept { return data_.data(); }

	// -- capacity --
	[[nodiscard]] std::size_t size() const noexcept { return data_.size(); }
	[[nodiscard]] std::size_t capacity() const noexcept { return data_.capacity(); }
	[[nodiscard]] bool isEmpty() const noexcept { return data_.empty(); }
	void reserve(std::size_t n) { data_.reserve(n); }
	void resize(std::size_t n) { data_.resize(n); }

	// -- modifiers --
	void push_back(const T& v) { data_.push_back(v); }
	void push_back(T&& v) { data_.push_back(std::move(v)); }

	template <typename... Args>
	T& emplace_back(Args&&... args) {
		return data_.emplace_back(std::forward<Args>(args)...);
	}

	void pop_back() { data_.pop_back(); }

	void insert(std::size_t index, const T& v) { data_.insert(data_.begin() + static_cast<std::ptrdiff_t>(index), v); }
	void erase(std::size_t index) { data_.erase(data_.begin() + static_cast<std::ptrdiff_t>(index)); }

	void removeAll(const T& v) {
		data_.erase(std::remove(data_.begin(), data_.end(), v), data_.end());
	}

	void clear() noexcept { data_.clear(); }

	// -- search --
	[[nodiscard]] int indexOf(const T& v) const {
		for (std::size_t i = 0; i < data_.size(); ++i)
			if (data_[i] == v)
				return static_cast<int>(i);
		return -1;
	}
	[[nodiscard]] bool contains(const T& v) const { return indexOf(v) >= 0; }

	// -- iteration --
	[[nodiscard]] iterator begin() noexcept { return data_.begin(); }
	[[nodiscard]] iterator end() noexcept { return data_.end(); }
	[[nodiscard]] const_iterator begin() const noexcept { return data_.begin(); }
	[[nodiscard]] const_iterator end() const noexcept { return data_.end(); }

private:
	std::vector<T> data_;
};

} // namespace ae