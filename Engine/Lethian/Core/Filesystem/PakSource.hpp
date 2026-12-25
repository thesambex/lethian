#pragma once

#include <cstdint>
#include <unordered_map>

#include "../CoreApi.hpp"
#include "PlatformStorage.hpp"

namespace leth
{
	class LETH_CORE_API PakSource : public IFileSource
	{
	public:
		[[nodiscard]] static std::unique_ptr<PakSource> Create(std::unique_ptr<IFileBlob> package);

		PakSource(const PakSource &) = delete;
		PakSource &operator=(const PakSource &) = delete;

		[[nodiscard]] bool Exists(std::string_view path) const override;
		[[nodiscard]] std::optional<FileData> Read(std::string_view path) const override;
		[[nodiscard]] std::vector<std::string> GetPaths() const override;

	private:
		struct Entry
		{
			std::span<const std::byte> data;
			std::uint64_t uncompressedSize;
			std::uint32_t compressionMethod;
		};

		explicit PakSource(std::unique_ptr<IFileBlob> package);

		[[nodiscard]] bool ParseIndex();

	private:
		std::unique_ptr<IFileBlob> m_Package;
		std::unordered_map<std::string_view, Entry> m_Index;
	};
} // namespace leth
