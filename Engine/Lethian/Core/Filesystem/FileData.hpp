#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

namespace leth
{
	class FileData
	{
	public:
		explicit FileData(std::span<const std::byte> view) : m_Data(view)
		{
		}

		FileData(std::unique_ptr<std::byte[]> storage, std::size_t size)
			: m_Storage(std::move(storage)), m_Data(m_Storage.get(), size)
		{
		}

		[[nodiscard]] std::span<const std::byte> GetData() const
		{
			return m_Data;
		}

		[[nodiscard]] std::string_view GetText() const
		{
			return {reinterpret_cast<const char *>(m_Data.data()), m_Data.size()};
		}

	private:
		std::unique_ptr<std::byte[]> m_Storage;
		std::span<const std::byte> m_Data;
	};
} // namespace leth
