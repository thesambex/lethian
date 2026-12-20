#include "PakReader.hpp"

#include "WinPakReader.hpp"

leth::PakReader::PakReader() = default;
leth::PakReader::~PakReader() = default;
leth::PakReader::PakReader(PakReader &&) noexcept = default;
leth::PakReader &leth::PakReader::operator=(PakReader &&) noexcept = default;

bool leth::PakReader::Open(const std::filesystem::path &pakPath)
{
	if (!m_Reader)
		m_Reader = std::make_unique<WinPakReader>();
	return m_Reader->Open(pakPath);
}

void leth::PakReader::Close()
{
	if (m_Reader)
		m_Reader->Close();
}

bool leth::PakReader::IsOpen() const noexcept
{
	return m_Reader && m_Reader->IsOpen();
}

std::size_t leth::PakReader::GetEntryCount() const noexcept
{
	return m_Reader ? m_Reader->GetEntryCount() : 0;
}

bool leth::PakReader::Contains(std::string_view path) const
{
	return m_Reader && m_Reader->Contains(path);
}

std::optional<std::uint64_t> leth::PakReader::GetSize(std::string_view path) const
{
	if (!m_Reader)
		return std::nullopt;
	return m_Reader->GetSize(path);
}

std::optional<std::span<const std::byte>> leth::PakReader::Read(std::string_view path,
																std::vector<std::byte> &scratch) const
{
	if (!m_Reader)
		return std::nullopt;
	return m_Reader->Read(path, scratch);
}

std::optional<std::string_view> leth::PakReader::ReadText(std::string_view path, std::vector<std::byte> &scratch) const
{
	if (!m_Reader)
		return std::nullopt;
	return m_Reader->ReadText(path, scratch);
}
