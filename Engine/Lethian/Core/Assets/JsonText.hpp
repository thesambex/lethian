#pragma once

#include <array>
#include <charconv>
#include <cstdlib>
#include <string>

#include <nlohmann/json.hpp>

#include "../Math/Vector2.hpp"

namespace leth
{
	[[nodiscard]] inline nlohmann::ordered_json ToJsonNumber(float value)
	{
		if (value >= -1e9f && value <= 1e9f && value == static_cast<float>(static_cast<std::int64_t>(value)))
			return static_cast<std::int64_t>(value);

		std::array<char, 64> text{};
		std::to_chars(text.data(), text.data() + text.size() - 1, value);
		return std::strtod(text.data(), nullptr);
	}

	[[nodiscard]] inline nlohmann::ordered_json ToJson(Vector2 value)
	{
		return nlohmann::ordered_json::array({ToJsonNumber(value.x), ToJsonNumber(value.y)});
	}

	inline void WriteJsonText(const nlohmann::ordered_json &json, std::string &text, int depth = 0)
	{
		const auto isFlat = [](const nlohmann::ordered_json &value) {
			for (const auto &item : value)
			{
				if (item.is_structured() || item.is_string())
					return false;
			}
			return true;
		};

		if (!json.is_structured() || json.empty() || (json.is_array() && isFlat(json)))
		{
			const std::string value = json.dump();
			for (const char character : value)
			{
				text += character;
				if (character == ',' && json.is_array())
					text += ' ';
			}
			return;
		}

		const std::string indent(static_cast<std::size_t>(depth + 1) * 4, ' ');
		text += json.is_object() ? "{\n" : "[\n";

		std::size_t index = 0;
		for (const auto &[key, value] : json.items())
		{
			text += indent;
			if (json.is_object())
				text += nlohmann::json(key).dump() + ": ";
			WriteJsonText(value, text, depth + 1);
			text += ++index < json.size() ? ",\n" : "\n";
		}

		text.append(static_cast<std::size_t>(depth) * 4, ' ');
		text += json.is_object() ? '}' : ']';
	}

	[[nodiscard]] inline std::string ToJsonText(const nlohmann::ordered_json &json)
	{
		std::string text;
		WriteJsonText(json, text);
		text += '\n';
		return text;
	}
} // namespace leth
