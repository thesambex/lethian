#include "ConfigSource.hpp"

#include <limits>

#include <nlohmann/json.hpp>

#include "../Utils/Logger.hpp"

namespace
{
	void Flatten(const nlohmann::json &json, const std::string &prefix, std::string_view name,
				 leth::ConfigValues &values)
	{
		for (const auto &[key, value] : json.items())
		{
			const std::string path = prefix.empty() ? key : prefix + '.' + key;

			if (value.is_object())
				Flatten(value, path, name, values);
			else if (value.is_boolean())
				values.insert_or_assign(path, value.get<bool>());
			else if (value.is_number_unsigned() &&
					 value.get<std::uint64_t>() > static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))
				values.insert_or_assign(path, value.get<double>());
			else if (value.is_number_integer())
				values.insert_or_assign(path, value.get<std::int64_t>());
			else if (value.is_number_float())
				values.insert_or_assign(path, value.get<double>());
			else if (value.is_string())
				values.insert_or_assign(path, value.get<std::string>());
			else
				LETH_CORE_WARN("[Config] {}: \"{}\" has an unsupported type, ignoring.", name, path);
		}
	}
} // namespace

namespace leth
{
	std::optional<ConfigValues> ParseConfig(std::string_view text, std::string_view name)
	{
		try
		{
			const auto json = nlohmann::json::parse(text, nullptr, true, true);
			if (!json.is_object())
			{
				LETH_CORE_ERROR("[Config] {}: expected an object at the root.", name);
				return std::nullopt;
			}

			ConfigValues values;
			Flatten(json, {}, name, values);
			return values;
		}
		catch (const nlohmann::json::exception &error)
		{
			LETH_CORE_ERROR("[Config] Invalid {}: {}", name, error.what());
			return std::nullopt;
		}
	}
} // namespace leth
