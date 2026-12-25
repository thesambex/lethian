#include <fstream>
#include <iostream>

#include <lz4/lz4.h>

#include "PakWritter.hpp"

namespace
{
	std::string PathToUtf8(const std::filesystem::path &path)
	{
		const std::u8string utf8 = path.generic_u8string();
		return std::string(reinterpret_cast<const char *>(utf8.data()), utf8.size());
	}
} // namespace

void PakWritter::AddFile(const std::filesystem::path &inputPath, const std::filesystem::path &path)
{
	std::ifstream file(inputPath, std::ios::binary);
	if (!file)
	{
		std::cerr << "Failed to open input file." << std::endl;
		return;
	}

	std::vector<char> data(std::istreambuf_iterator<char>(file), {});

	const std::size_t uncompressedSize = data.size();

	int compressedSize = 0;
	auto payload = Compress(data, compressedSize);
	std::uint32_t compressionMethod = 1;

	// LZ4 can expand incompressible data (common for already-compressed binary
	// assets) and tiny files: store the bytes raw in that case.
	if (compressedSize <= 0 || static_cast<std::size_t>(compressedSize) >= uncompressedSize)
	{
		payload = std::move(data);
		compressedSize = static_cast<int>(uncompressedSize);
		compressionMethod = 0;
	}

	const std::string storedPath = PathToUtf8(path);

	leth::PakEntry entry{.offset = m_DataOffset,
						 .uncompressedSize = uncompressedSize,
						 .compressionMethod = compressionMethod,
						 .pathLength = static_cast<std::uint32_t>(storedPath.size())};

	entry.compressedSize = compressedSize;

	m_Entries.emplace_back(entry, storedPath);
	m_DataOffset += static_cast<std::uint64_t>(payload.size());
	m_Files.emplace_back(std::move(payload));

	std::cout << storedPath << ": " << uncompressedSize << " -> " << entry.compressedSize << " bytes ("
			  << (compressionMethod == 0 ? "stored" : "lz4") << ")\n";
}

void PakWritter::Write(const std::filesystem::path &output)
{
	std::ofstream file(output, std::ios::binary | std::ios::trunc);
	if (!file)
	{
		std::cerr << "Failed to open output file." << std::endl;
		return;
	}

	leth::PakHeader header{.version = 1, .fileCount = static_cast<std::uint32_t>(m_Entries.size())};

	// Reserve the header at offset 0; data starts right after it. The header is
	// rewritten at the end once indexOffset is known.
	file.seekp(static_cast<std::streamoff>(sizeof(leth::PakHeader)));

	std::uint64_t offset = sizeof(leth::PakHeader);

	for (const auto &data : m_Files)
	{
		file.write(data.data(), data.size());
		offset += data.size();
	}

	header.indexOffset = offset;

	for (const auto &[entry, path] : m_Entries)
	{
		file.write(reinterpret_cast<const char *>(&entry), sizeof(leth::PakEntry));

		file.write(path.data(), path.size());
	}

	file.seekp(0);

	file.write(reinterpret_cast<const char *>(&header), sizeof(leth::PakHeader));
}

std::vector<char> PakWritter::Compress(const std::vector<char> &data, int &compressedSize)
{
	const int sourceSize = static_cast<int>(data.size());
	const int maxCompressedSize = LZ4_compressBound(sourceSize);

	std::vector<char> compressed(maxCompressedSize);

	compressedSize = LZ4_compress_default(data.data(), compressed.data(), sourceSize, maxCompressedSize);
	if (compressedSize <= 0)
	{
		compressedSize = 0;
		return {};
	}

	compressed.resize(compressedSize);

	return compressed;
}
