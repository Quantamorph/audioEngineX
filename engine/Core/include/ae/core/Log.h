#pragma once

// audioEngine Core - logging.
//
// A small, extensible logging facility:
//   * Global minimum level filter (cheap, atomic).
//   * Pluggable sinks (LogSink interface): stderr by default, optional file,
//     and an RT-safe lock-free ring buffer for the audio thread.
//   * The legacy static Log::Info/Warn/Error API is preserved.
//
// RT note: LogToRing / WriteRT is the only RT-safe path (no allocation, no
// locks, no I/O). The default stderr sink and file sink are for control /
// message threads.

#include <ae/core/Export.h>
#include <ae/core/String.h>

#include <array>
#include <atomic>
#include <string_view>
#include <vector>

namespace ae {

enum class LogLevel { Trace = 0, Debug = 1, Info = 2, Warn = 3, Error = 4 };

// Abstract sink. Implementations must be thread-safe.
class AE_CORE_API LogSink {
public:
	virtual ~LogSink() = default;
	virtual void Write(LogLevel level, std::string_view message) = 0;
};

// Writes to stderr (default sink).
class AE_CORE_API StderrSink : public LogSink {
public:
	void Write(LogLevel level, std::string_view message) override;
};

// A fixed-capacity, lock-free ring buffer of log lines. RT-safe producer.
// Consumers drain via ReadAll(). Each slot stores a fixed-size char buffer,
// so no allocation occurs on the hot path (messages are truncated).
class AE_CORE_API RingLogSink : public LogSink {
public:
	static constexpr std::size_t kSlots = 256;
	static constexpr std::size_t kMsgSize = 128;

	RingLogSink() = default;
	void Write(LogLevel level, std::string_view message) override;

	// Drain all currently buffered lines as formatted strings.
	std::vector<String> ReadAll();

private:
	struct Slot {
		std::atomic<int> level{ 0 };
		std::atomic<int> len{ 0 };
		char data[kMsgSize];
	};
	std::array<Slot, kSlots> slots_{};
	std::atomic<std::size_t> write_{ 0 };
	std::atomic<std::size_t> read_{ 0 };
};

// The central logger. Thread-safe. Owns the sink list and level filter.
class AE_CORE_API Log {
public:
	// Set the global minimum level (messages below are dropped).
	static void SetLevel(LogLevel level) noexcept;
	static LogLevel Level() noexcept;

	// Add a sink (caller retains ownership). Default: one StderrSink.
	static void AddSink(LogSink* sink);
	static void ClearSinks();

	// Core write path.
	static void Write(LogLevel level, std::string_view message);

	// RT-safe: push a line into every registered RingLogSink.
	// (Non-ring sinks are skipped on this path.)
	static void WriteRT(std::string_view message);

	// Legacy convenience API.
	static void Trace(std::string_view m) { Write(LogLevel::Trace, m); }
	static void Debug(std::string_view m) { Write(LogLevel::Debug, m); }
	static void Info(std::string_view m)  { Write(LogLevel::Info, m); }
	static void Warn(std::string_view m)  { Write(LogLevel::Warn, m); }
	static void Error(std::string_view m) { Write(LogLevel::Error, m); }

private:
	static std::atomic<int>& LevelRef();
	static std::vector<LogSink*>& SinksRef();
	static std::atomic<bool>& InitRef();
	static void EnsureInit();
};

} // namespace ae