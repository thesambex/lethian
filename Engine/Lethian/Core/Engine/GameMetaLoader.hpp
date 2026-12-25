#pragma once

#include <optional>
#include <string_view>

#include "EngineFramework.hpp"

namespace leth
{
	class IFileSource;

	class LETH_CORE_API GameMetaLoader
	{
	public:
		static constexpr std::string_view FileName = "game_meta.json";

		[[nodiscard]] static std::optional<GameMeta> Load(const IFileSource &source);
	};
} // namespace leth
