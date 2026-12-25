#pragma once

#include <memory>
#include <vector>

#include <spdlog/spdlog.h>

#include "../CoreApi.hpp"

namespace leth
{
	class LETH_CORE_API Logger
	{
	public:
		static void Initialize(const std::vector<spdlog::sink_ptr> &extraSinks = {});

		inline static const std::shared_ptr<spdlog::logger> &GetCoreLogger()
		{
			return s_CoreLogger;
		}

		inline static const std::shared_ptr<spdlog::logger> &GetClientLogger()
		{
			return s_ClientLogger;
		}

	private:
		static std::shared_ptr<spdlog::logger> s_CoreLogger;
		static std::shared_ptr<spdlog::logger> s_ClientLogger;
	};
} // namespace leth

#define LETH_CORE_TRACE(...) ::leth::Logger::GetCoreLogger()->trace(__VA_ARGS__)
#define LETH_CORE_INFO(...) ::leth::Logger::GetCoreLogger()->info(__VA_ARGS__)
#define LETH_CORE_WARN(...) ::leth::Logger::GetCoreLogger()->warn(__VA_ARGS__)
#define LETH_CORE_ERROR(...) ::leth::Logger::GetCoreLogger()->error(__VA_ARGS__)
#define LETH_CORE_CRITICAL(...) ::leth::Logger::GetCoreLogger()->critical(__VA_ARGS__)

#define LETH_LOG_TRACE(...) ::leth::Logger::GetClientLogger()->trace(__VA_ARGS__)
#define LETH_LOG_INFO(...) ::leth::Logger::GetClientLogger()->info(__VA_ARGS__)
#define LETH_LOG_WARN(...) ::leth::Logger::GetClientLogger()->warn(__VA_ARGS__)
#define LETH_LOG_ERROR(...) ::leth::Logger::GetClientLogger()->error(__VA_ARGS__)
#define LETH_LOG_CRITICAL(...) ::leth::Logger::GetClientLogger()->critical(__VA_ARGS__)
