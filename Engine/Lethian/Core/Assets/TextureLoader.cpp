#include "TextureLoader.hpp"

#include "../Filesystem/VirtualFileSystem.hpp"
#include "../Utils/Logger.hpp"
#include "Dds.hpp"

namespace leth
{
	std::optional<TextureData> TextureLoader::Load(const VirtualFileSystem &vfs, std::string_view path)
	{
		const std::size_t nameStart = path.find_last_of("/\\") + 1;
		const std::size_t extension = path.rfind('.');
		const bool hasExtension = extension != std::string_view::npos && extension > nameStart;

		std::string cookedPath(hasExtension ? path.substr(0, extension) : path);
		cookedPath += ".dds";

		const auto file = vfs.Read(cookedPath);
		if (!file)
			return std::nullopt;

		auto texture = ReadDds(file->GetData());
		if (!texture)
			LETH_CORE_ERROR("[Texture] Invalid or unsupported DDS file: {}", cookedPath);
		return texture;
	}
} // namespace leth
