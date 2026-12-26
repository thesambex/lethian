#include "ConfigProvider.hpp"

#include <utility>

#include "../Utils/Logger.hpp"

namespace
{
	template <typename T> const T *Find(const leth::ConfigValues &values, std::string_view key)
	{
		const auto it = values.find(key);
		if (it == values.end())
			return nullptr;

		const T *value = std::get_if<T>(&it->second);
		if (!value)
			LETH_CORE_WARN("[Config] \"{}\" has the wrong type, using the default.", key);
		return value;
	}
} // namespace

namespace leth
{
	void ConfigProvider::AddSource(std::unique_ptr<IConfigSource> source)
	{
		if (source)
			m_Sources.push_back(std::move(source));
	}

	void ConfigProvider::Load()
	{
		m_Values.clear();

		for (const auto &source : m_Sources)
		{
			auto values = source->Load();
			if (!values)
				continue;

			for (auto &[key, value] : *values)
				m_Values.insert_or_assign(key, std::move(value));

			LETH_CORE_INFO("[Config] Loaded {}.", source->GetName());
		}
	}

	bool ConfigProvider::GetBool(std::string_view key, bool fallback) const
	{
		const auto *value = Find<bool>(m_Values, key);
		return value ? *value : fallback;
	}

	std::int64_t ConfigProvider::GetInt(std::string_view key, std::int64_t fallback, std::int64_t min,
										std::int64_t max) const
	{
		const auto *value = Find<std::int64_t>(m_Values, key);
		if (!value)
			return fallback;

		if (*value < min || *value > max)
		{
			LETH_CORE_WARN("[Config] \"{}\" must be between {} and {}, using the default.", key, min, max);
			return fallback;
		}

		return *value;
	}

	double ConfigProvider::GetFloat(std::string_view key, double fallback) const
	{
		if (const auto it = m_Values.find(key); it != m_Values.end())
		{
			if (const auto *integer = std::get_if<std::int64_t>(&it->second))
				return static_cast<double>(*integer);
		}

		const auto *value = Find<double>(m_Values, key);
		return value ? *value : fallback;
	}

	std::string ConfigProvider::GetString(std::string_view key, std::string_view fallback) const
	{
		const auto *value = Find<std::string>(m_Values, key);
		return value ? *value : std::string(fallback);
	}
} // namespace leth
