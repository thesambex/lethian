#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>

#include "FileSource.hpp"

namespace leth
{
	class IFileBlob
	{
	public:
		virtual ~IFileBlob() = default;

		[[nodiscard]] virtual std::span<const std::byte> GetData() const = 0;
	};

	class IPlatformStorage
	{
	public:
		virtual ~IPlatformStorage() = default;

		[[nodiscard]] virtual std::unique_ptr<IFileBlob> OpenPackage(std::string_view name) const = 0;
		[[nodiscard]] virtual std::unique_ptr<IFileSource> OpenDirectory(const std::filesystem::path &path) const = 0;
	};
} // namespace leth
