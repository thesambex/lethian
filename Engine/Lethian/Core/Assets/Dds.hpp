#pragma once

#include <optional>
#include <span>

#include "Texture.hpp"

namespace leth
{
	[[nodiscard]] LETH_CORE_API std::optional<TextureData> ReadDds(std::span<const std::byte> file);
	[[nodiscard]] LETH_CORE_API std::vector<std::byte> WriteDds(const TextureData &texture);
} // namespace leth
