#include <ae/core/Log.h>

#include <cstdio>
#include <mutex>

namespace ae {
namespace {

const char* LevelName(LogLevel level) {
	switch (level) {
		case LogLevel::Trace: return "TRACE";
		case LogLevel::Debug: return "DEBUG";
		case LogLevel::Info:  return "INFO ";
		case LogLevel::Warn:  return "WARN ";
		case LogLevel::Error: return "ERROR";
	}
	return "?????";
}

std::mutex g_sinkMutex;

} // namespace

// -- StderrSink --
void StderrSink::Write(LogLevel level, std::string_view message) {
	std::fprintf(stderr, "[ae][%s] %.*s\n", LevelName(level),
				 static_cast<int>(message.size()), message.data());
}

// -- RingLogSink --
void RingLogSink::Write(LogLevel level, std::string_view message) {
	const std::size_t idx = write_.load(std::memory_order_relaxed) % kSlots;
	Slot& s = slots_[idx];
	const std::size_t n = message.size() < (kMsgSize - 1) ? message.size()
														  : (kMsgSize - 1);
	for (std::size_t i = 0; i < n; ++i)
		s.data[i] = message[i];
	s.data[n] = '\0';
	s.len.store(static_cast<int>(n), std::memory_order_relaxed);
	s.level.store(static_cast<int>(level), std::memory_order_release);
	write_.fetch_add(1, std::memory_order_release);
}

std::vector<String> RingLogSink::ReadAll() {
	std::vector<String> out;
	std::size_t w = write_.load(std::memory_order_acquire);
	std::size_t r = read_.load(std::memory_order_relaxed);
	while (r < w) {
		Slot& s = slots_[r % kSlots];
		int len = s.len.load(std::memory_order_relaxed);
		if (len < 0) len = 0;
		out.emplace_back(std::string(s.data, static_cast<std::size_t>(len)));
		++r;
	}
	read_.store(w, std::memory_order_release);
	return out;
}

// -- Log (central) --
std::atomic<int>& Log::LevelRef() {
	static std::atomic<int> level{ static_cast<int>(LogLevel::Info) };
	return level;
}

std::vector<LogSink*>& Log::SinksRef() {
	static std::vector<LogSink*> sinks;
	return sinks;
}

std::atomic<bool>& Log::InitRef() {
	static std::atomic<bool> init{ false };
	return init;
}

void Log::EnsureInit() {
	if (InitRef().exchange(true)) return;
	SinksRef().push_back(new StderrSink()); // intentionally leaked: process-lifetime
}

void Log::SetLevel(LogLevel level) noexcept {
	LevelRef().store(static_cast<int>(level), std::memory_order_relaxed);
}

LogLevel Log::Level() noexcept {
	return static_cast<LogLevel>(LevelRef().load(std::memory_order_relaxed));
}

void Log::AddSink(LogSink* sink) {
	EnsureInit();
	std::lock_guard<std::mutex> lk(g_sinkMutex);
	SinksRef().push_back(sink);
}

void Log::ClearSinks() {
	EnsureInit();
	std::lock_guard<std::mutex> lk(g_sinkMutex);
	SinksRef().clear();
}

void Log::Write(LogLevel level, std::string_view message) {
	EnsureInit();
	if (static_cast<int>(level) < LevelRef().load(std::memory_order_relaxed))
		return;
	std::lock_guard<std::mutex> lk(g_sinkMutex);
	for (LogSink* s : SinksRef())
		s->Write(level, message);
}

void Log::WriteRT(std::string_view message) {
	EnsureInit();
	// Only ring sinks are safe here; no lock, no allocation, no I/O.
	for (LogSink* s : SinksRef()) {
		if (auto* ring = dynamic_cast<RingLogSink*>(s))
			ring->Write(LogLevel::Info, message);
	}
}

} // namespace ae