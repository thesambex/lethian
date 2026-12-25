#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../CoreApi.hpp"
#include "FileSource.hpp"

namespace leth
{
	class LETH_CORE_API VirtualFileSystem
	{
	public:
		VirtualFileSystem() = default;

		VirtualFileSystem(const VirtualFileSystem &) = delete;
		VirtualFileSystem &operator=(const VirtualFileSystem &) = delete;

		bool Mount(std::unique_ptr<IFileSource> source);
		void UnmountAll();

		[[nodiscard]] bool Exists(std::string_view path) const;
		[[nodiscard]] std::optional<FileData> Read(std::string_view path) const;

		[[nodiscard]] static std::optional<std::string> Normalize(std::string_view path);

	private:
		std::vector<std::unique_ptr<IFileSource>> m_Sources;
	};
} // namespace leth
