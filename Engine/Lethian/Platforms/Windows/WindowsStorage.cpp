#include "WindowsStorage.hpp"

#include <Lethian/Core/Utils/FileSystem.hpp>
#include <Lethian/Core/Utils/Logger.hpp>

#include <algorithm>
#include <functional>
#include <limits>
#include <string>
#include <unordered_set>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace
{
	class Handle
	{
	public:
		explicit Handle(HANDLE handle) : m_Handle(handle == INVALID_HANDLE_VALUE ? nullptr : handle)
		{
		}

		~Handle()
		{
			if (m_Handle)
				CloseHandle(m_Handle);
		}

		Handle(const Handle &) = delete;
		Handle &operator=(const Handle &) = delete;

		explicit operator bool() const
		{
			return m_Handle != nullptr;
		}

		[[nodiscard]] HANDLE Get() const
		{
			return m_Handle;
		}

	private:
		HANDLE m_Handle;
	};

	struct PathHash
	{
		using is_transparent = void;

		std::size_t operator()(std::string_view path) const noexcept
		{
			return std::hash<std::string_view>{}(path);
		}
	};

	std::wstring ToWide(std::string_view text)
	{
		const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
		std::wstring result(static_cast<std::size_t>(size), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
		return result;
	}

	std::string ToUtf8(std::wstring_view text)
	{
		const int size =
			WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
		std::string result(static_cast<std::size_t>(size), '\0');
		WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr,
							nullptr);
		return result;
	}

	std::wstring ToExtendedPath(const std::filesystem::path &path)
	{
		std::error_code error;
		std::wstring result = std::filesystem::absolute(path, error).lexically_normal().make_preferred().wstring();

		while (!result.empty() && result.back() == L'\\')
			result.pop_back();

		if (result.starts_with(L"\\\\?\\"))
			return result;
		if (result.starts_with(L"\\\\"))
			return L"\\\\?\\UNC" + result.substr(1);
		return L"\\\\?\\" + result;
	}

	class MappedFile : public leth::IFileBlob
	{
	public:
		explicit MappedFile(std::span<const std::byte> data) : m_Data(data)
		{
		}

		~MappedFile() override
		{
			UnmapViewOfFile(m_Data.data());
		}

		std::span<const std::byte> GetData() const override
		{
			return m_Data;
		}

	private:
		std::span<const std::byte> m_Data;
	};

	class DirectorySource : public leth::IFileSource
	{
	public:
		explicit DirectorySource(std::wstring root) : m_Root(std::move(root))
		{
		}

		[[nodiscard]] bool Scan()
		{
			std::vector<std::string> pending = {""};
			bool isRoot = true;

			while (!pending.empty())
			{
				const std::string directory = std::move(pending.back());
				pending.pop_back();

				if (!ScanDirectory(directory, pending))
				{
					if (isRoot)
						return false;
					LETH_CORE_WARN("[Filesystem] Failed to read directory: {}", directory);
				}
				isRoot = false;
			}

			return true;
		}

		bool Exists(std::string_view path) const override
		{
			if (m_Files.contains(path))
				return true;

			const auto similar = std::ranges::find_if(m_Files, [&](const std::string &file) {
				return file.size() == path.size() && _strnicmp(file.data(), path.data(), path.size()) == 0;
			});
			if (similar != m_Files.end())
				LETH_CORE_WARN("[Filesystem] Path case mismatch: {} should be {}", path, *similar);

			return false;
		}

		std::optional<leth::FileData> Read(std::string_view path) const override
		{
			if (!m_Files.contains(path))
				return std::nullopt;

			const Handle file(CreateFileW(ToNative(path).c_str(), GENERIC_READ,
										  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
										  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));

			LARGE_INTEGER fileSize{};
			if (!file || !GetFileSizeEx(file.Get(), &fileSize))
			{
				LETH_CORE_ERROR("[Filesystem] Failed to open {}: error {}", path, GetLastError());
				return std::nullopt;
			}

			const auto size = static_cast<std::size_t>(fileSize.QuadPart);
			auto storage = std::make_unique_for_overwrite<std::byte[]>(size);

			for (std::size_t offset = 0; offset < size;)
			{
				constexpr std::size_t maxChunk = 1u << 30;
				const auto chunk = static_cast<DWORD>(std::min(size - offset, maxChunk));

				DWORD read = 0;
				if (!ReadFile(file.Get(), storage.get() + offset, chunk, &read, nullptr) || read == 0)
				{
					LETH_CORE_ERROR("[Filesystem] Failed to read {}: error {}", path, GetLastError());
					return std::nullopt;
				}
				offset += read;
			}

			return leth::FileData(std::move(storage), size);
		}

		std::vector<std::string> GetPaths() const override
		{
			return {m_Files.begin(), m_Files.end()};
		}

	private:
		[[nodiscard]] std::wstring ToNative(std::string_view path) const
		{
			std::wstring result = m_Root;
			if (!path.empty())
			{
				result += L'\\';
				result += ToWide(path);
				std::ranges::replace(result, L'/', L'\\');
			}
			return result;
		}

		[[nodiscard]] bool ScanDirectory(const std::string &directory, std::vector<std::string> &pending)
		{
			WIN32_FIND_DATAW entry{};
			const HANDLE search = FindFirstFileExW((ToNative(directory) + L"\\*").c_str(), FindExInfoBasic, &entry,
												   FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
			if (search == INVALID_HANDLE_VALUE)
				return false;

			do
			{
				const std::wstring_view name = entry.cFileName;
				if (name == L"." || name == L"..")
					continue;

				std::string path = directory.empty() ? ToUtf8(name) : directory + '/' + ToUtf8(name);

				const bool isLink = (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
									IsReparseTagNameSurrogate(entry.dwReserved0);
				if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
					m_Files.insert(std::move(path));
				else if (!isLink)
					pending.push_back(std::move(path));
			} while (FindNextFileW(search, &entry));

			const bool isComplete = GetLastError() == ERROR_NO_MORE_FILES;
			FindClose(search);
			return isComplete;
		}

	private:
		std::wstring m_Root;
		std::unordered_set<std::string, PathHash, std::equal_to<>> m_Files;
	};
} // namespace

namespace leth
{
	std::unique_ptr<IFileBlob> WindowsStorage::OpenPackage(std::string_view name) const
	{
		const std::wstring path = ToExtendedPath(FileSystem::GetExecutableDir() / ToWide(name));

		const Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
									  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr));

		LARGE_INTEGER size{};
		if (!file || !GetFileSizeEx(file.Get(), &size) || size.QuadPart == 0)
		{
			LETH_CORE_ERROR("[Filesystem] Failed to open package: {}", name);
			return nullptr;
		}

		const Handle mapping(CreateFileMappingW(file.Get(), nullptr, PAGE_READONLY, 0, 0, nullptr));
		const void *view = mapping ? MapViewOfFile(mapping.Get(), FILE_MAP_READ, 0, 0, 0) : nullptr;
		if (!view)
		{
			LETH_CORE_ERROR("[Filesystem] Failed to map package {}: error {}", name, GetLastError());
			return nullptr;
		}

		return std::make_unique<MappedFile>(
			std::span(static_cast<const std::byte *>(view), static_cast<std::size_t>(size.QuadPart)));
	}

	std::unique_ptr<IFileSource> WindowsStorage::OpenDirectory(const std::filesystem::path &path) const
	{
		auto source = std::make_unique<DirectorySource>(ToExtendedPath(path));
		if (!source->Scan())
		{
			LETH_CORE_ERROR("[Filesystem] Failed to open directory: {}", ToUtf8(path.wstring()));
			return nullptr;
		}

		LETH_CORE_INFO("[Filesystem] Mapped {} file(s) from {}", source->GetPaths().size(), ToUtf8(path.wstring()));
		return source;
	}
} // namespace leth
