#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "FileData.hpp"

namespace leth
{
	class IFileSource
	{
	public:
		virtual ~IFileSource() = default;

		[[nodiscard]] virtual bool Exists(std::string_view path) const = 0;
		[[nodiscard]] virtual std::optional<FileData> Read(std::string_view path) const = 0;
		[[nodiscard]] virtual std::vector<std::string> GetPaths() const = 0;
	};
} // namespace leth
