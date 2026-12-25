#include "FileSystem.hpp"

#include <fstream>

#ifdef _WIN32
#include <Windows.h>
#endif // _WIN32

namespace leth
{
	std::filesystem::path FileSystem::GetExecutableDir()
	{
#ifdef _WIN32
		std::vector<wchar_t> buffer(MAX_PATH);

		DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		while (length == buffer.size())
		{
			buffer.resize(buffer.size() * 2);
			length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		}

		return std::filesystem::path(buffer.data(), buffer.data() + length).parent_path();
#else
		return std::filesystem::current_path();
#endif // _WIN32
	}

	std::optional<std::vector<std::byte>> FileSystem::ReadBinary(const std::filesystem::path &path)
	{
		std::ifstream file(path, std::ios::binary | std::ios::ate);
		if (!file)
			return std::nullopt;

		const std::streamoff size = file.tellg();
		if (size < 0)
			return std::nullopt;

		std::vector<std::byte> data(static_cast<std::size_t>(size));

		file.seekg(0);
		if (!file.read(reinterpret_cast<char *>(data.data()), size))
			return std::nullopt;

		return data;
	}
} // namespace leth
