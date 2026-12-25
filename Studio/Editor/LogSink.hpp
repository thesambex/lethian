#pragma once

#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

#include <spdlog/sinks/base_sink.h>

struct LogEntry
{
	spdlog::level::level_enum level = spdlog::level::info;
	std::string time;
	std::string logger;
	std::string text;
};

class LogSink final : public spdlog::sinks::base_sink<std::mutex>
{
public:
	static constexpr std::size_t MaxEntries = 10000;

	[[nodiscard]] std::vector<LogEntry> TakeEntries();

protected:
	void sink_it_(const spdlog::details::log_msg &message) override;
	void flush_() override;

private:
	std::vector<LogEntry> m_Entries;
};
