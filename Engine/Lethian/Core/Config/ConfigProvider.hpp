#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "../CoreApi.hpp"
#include "ConfigSource.hpp"

namespace leth
{
	class LETH_CORE_API ConfigProvider
	{
	public:
		ConfigProvider() = default;

		ConfigProvider(const ConfigProvider &) = delete;
		ConfigProvider &operator=(const ConfigProvider &) = delete;
		ConfigProvider(ConfigProvider &&) = default;
		ConfigProvider &operator=(ConfigProvider &&) = default;

		void AddSource(std::unique_ptr<IConfigSource> source);
		void Load();

		[[nodiscard]] bool GetBool(std::string_view key, bool fallback) const;
		[[nodiscard]] std::int64_t GetInt(std::string_view key, std::int64_t fallback, std::int64_t min,
										  std::int64_t max) const;
		[[nodiscard]] double GetFloat(std::string_view key, double fallback) const;
		[[nodiscard]] std::string GetString(std::string_view key, std::string_view fallback) const;

	private:
		std::vector<std::unique_ptr<IConfigSource>> m_Sources;
		ConfigValues m_Values;
	};
} // namespace leth
