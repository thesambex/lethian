#pragma once

#include <filesystem>

#include "ConfigSource.hpp"

namespace leth
{
	class LETH_CORE_API FileConfigSource : public IConfigSource
	{
	public:
		static constexpr std::string_view FileName = "game.config";

		explicit FileConfigSource(std::filesystem::path path);

		[[nodiscard]] std::string GetName() const override;
		[[nodiscard]] std::optional<ConfigValues> Load() const override;

	private:
		std::filesystem::path m_Path;
	};
} // namespace leth
