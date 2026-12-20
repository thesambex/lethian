#pragma once

#include <cstdint>

#include "../CoreApi.hpp"

namespace leth
{
	struct LETH_CORE_API PakHeader
	{
		char magic[4] = {'L', 'P', 'A', 'K'};
		std::uint32_t version;
		std::uint32_t fileCount;
		std::uint32_t indexOffset;
	};

	struct LETH_CORE_API PakEntry
	{
		std::uint64_t offset;
		std::uint64_t compressedSize;
		std::uint64_t uncompressedSize;
		std::uint32_t compressionMethod;
		std::uint32_t checksum;
		std::uint32_t pathLength;
	};
} // namespace leth
