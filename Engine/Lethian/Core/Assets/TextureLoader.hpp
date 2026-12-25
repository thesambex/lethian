#pragma once

#include <optional>
#include <string_view>

#include "Texture.hpp"

namespace leth
{
	class VirtualFileSystem;

	class LETH_CORE_API TextureLoader
	{
	public:
		[[nodiscard]] static std::optional<TextureData> Load(const VirtualFileSystem &vfs, std::string_view path);
	};
} // namespace leth
