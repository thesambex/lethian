#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#ifdef _MSC_VER
#include <spdlog/sinks/msvc_sink.h>
#endif

#include "Logger.hpp"

namespace leth
{
	std::shared_ptr<spdlog::logger> Logger::s_CoreLogger;
	std::shared_ptr<spdlog::logger> Logger::s_ClientLogger;

	void Logger::Initialize(const std::vector<spdlog::sink_ptr> &extraSinks)
	{
		if (s_CoreLogger)
			return;

		std::vector<spdlog::sink_ptr> logSinks;
		logSinks.emplace_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
		// logSinks.emplace_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>("leth.log", true));

#ifdef _MSC_VER
		logSinks.emplace_back(std::make_shared<spdlog::sinks::msvc_sink_mt>());
#endif

		logSinks[0]->set_pattern("%^[%T] %n: %v%$");
		logSinks[1]->set_pattern("[%T] [%l] %n: %v");

		logSinks[0]->set_pattern("%^[%T] %n: %v%$");
		logSinks[1]->set_pattern("[%T] [%l] %n: %v");

		logSinks.insert(logSinks.end(), extraSinks.begin(), extraSinks.end());

		s_CoreLogger = std::make_shared<spdlog::logger>("Lethian", begin(logSinks), end(logSinks));
		spdlog::register_logger(s_CoreLogger);
		s_CoreLogger->set_level(spdlog::level::trace);
		s_CoreLogger->flush_on(spdlog::level::trace);

		s_ClientLogger = std::make_shared<spdlog::logger>("Game", begin(logSinks), end(logSinks));
		spdlog::register_logger(s_ClientLogger);
		s_ClientLogger->set_level(spdlog::level::trace);
		s_ClientLogger->flush_on(spdlog::level::trace);
	}
} // namespace leth
