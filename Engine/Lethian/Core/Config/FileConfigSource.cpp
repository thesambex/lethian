#include "FileConfigSource.hpp"

#include <utility>

#include "../Utils/FileSystem.hpp"
#include "../Utils/Logger.hpp"

namespace leth
{
	FileConfigSource::FileConfigSource(std::filesystem::path path) : m_Path(std::move(path))
	{
	}

	std::string FileConfigSource::GetName() const
	{
		const std::u8string name = m_Path.u8string();
		return {name.begin(), name.end()};
	}

	std::optional<ConfigValues> FileConfigSource::Load() const
	{
		const auto data = FileSystem::ReadBinary(m_Path);
		if (!data)
		{
			LETH_CORE_WARN("[Config] {} could not be read.", GetName());
			return std::nullopt;
		}

		return ParseConfig({reinterpret_cast<const char *>(data->data()), data->size()}, GetName());
	}
} // namespace leth
