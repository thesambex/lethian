#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "../CoreApi.hpp"

namespace leth
{
	using ConfigValue = std::variant<bool, std::int64_t, double, std::string>;
	using ConfigValues = std::map<std::string, ConfigValue, std::less<>>;

	class IConfigSource
	{
	public:
		virtual ~IConfigSource() = default;

		[[nodiscard]] virtual std::string GetName() const = 0;
		[[nodiscard]] virtual std::optional<ConfigValues> Load() const = 0;
	};

	[[nodiscard]] LETH_CORE_API std::optional<ConfigValues> ParseConfig(std::string_view text, std::string_view name);
} // namespace leth
