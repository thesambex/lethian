#pragma once

#include <Lethian/Core/Filesystem/PlatformStorage.hpp>

#include "WindowsApi.hpp"

namespace leth
{
	class LETH_WINDOWS_API WindowsStorage : public IPlatformStorage
	{
	public:
		[[nodiscard]] std::unique_ptr<IFileBlob> OpenPackage(std::string_view name) const override;
		[[nodiscard]] std::unique_ptr<IFileSource> OpenDirectory(const std::filesystem::path &path) const override;
	};
} // namespace leth
