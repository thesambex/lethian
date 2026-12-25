#include "VirtualFileSystem.hpp"

#include "../Utils/Logger.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

namespace leth
{
	bool VirtualFileSystem::Mount(std::unique_ptr<IFileSource> source)
	{
		if (!source)
			return false;

		m_Sources.push_back(std::move(source));
		return true;
	}

	void VirtualFileSystem::UnmountAll()
	{
		m_Sources.clear();
	}

	bool VirtualFileSystem::Exists(std::string_view path) const
	{
		const auto normalized = Normalize(path);
		return normalized &&
			   std::ranges::any_of(m_Sources, [&](const auto &source) { return source->Exists(*normalized); });
	}

	std::optional<FileData> VirtualFileSystem::Read(std::string_view path) const
	{
		const auto normalized = Normalize(path);
		if (!normalized)
		{
			LETH_CORE_ERROR("[Filesystem] Invalid path: {}", path);
			return std::nullopt;
		}

		for (const auto &source : m_Sources | std::views::reverse)
		{
			if (source->Exists(*normalized))
				return source->Read(*normalized);
		}

		LETH_CORE_ERROR("[Filesystem] File not found: {}", *normalized);
		return std::nullopt;
	}

	std::optional<std::string> VirtualFileSystem::Normalize(std::string_view path)
	{
		if (path.empty() || path.front() == '/' || path.front() == '\\' || path.find(':') != std::string_view::npos)
			return std::nullopt;

		std::string result;
		result.reserve(path.size());

		while (!path.empty())
		{
			const std::size_t end = path.find_first_of("/\\");
			const std::string_view segment = path.substr(0, end);
			path.remove_prefix(end == std::string_view::npos ? path.size() : end + 1);

			if (segment.empty() || segment == ".")
				continue;

			if (segment == "..")
			{
				if (result.empty())
					return std::nullopt;

				const std::size_t parent = result.rfind('/');
				result.resize(parent == std::string::npos ? 0 : parent);
				continue;
			}

			if (!result.empty())
				result += '/';
			result += segment;
		}

		if (result.empty())
			return std::nullopt;

		return result;
	}
} // namespace leth
