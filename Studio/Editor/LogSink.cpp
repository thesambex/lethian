#include "LogSink.hpp"

#include <string_view>
#include <utility>

#include <spdlog/details/os.h>

std::vector<LogEntry> LogSink::TakeEntries()
{
	std::lock_guard lock(mutex_);
	return std::exchange(m_Entries, {});
}

void LogSink::sink_it_(const spdlog::details::log_msg &message)
{
	if (m_Entries.size() >= MaxEntries)
		m_Entries.erase(m_Entries.begin(), m_Entries.begin() + MaxEntries / 2);

	std::string_view text(message.payload.data(), message.payload.size());
	text = text.substr(0, text.find_last_not_of("\r\n") + 1);

	const std::tm time = spdlog::details::os::localtime(spdlog::log_clock::to_time_t(message.time));
	m_Entries.push_back({.level = message.level,
						 .time = spdlog::fmt_lib::format("{:02}:{:02}:{:02}", time.tm_hour, time.tm_min, time.tm_sec),
						 .logger = std::string(message.logger_name.data(), message.logger_name.size()),
						 .text = std::string(text)});
}

void LogSink::flush_()
{
}
