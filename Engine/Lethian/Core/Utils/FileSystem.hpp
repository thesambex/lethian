#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

#include "../CoreApi.hpp"

namespace leth
{
	class LETH_CORE_API FileSystem
	{
	public:
		[[nodiscard]] static std::filesystem::path GetExecutableDir();
		[[nodiscard]] static std::optional<std::vector<std::byte>> ReadBinary(const std::filesystem::path &path);
	};
} // namespace leth
