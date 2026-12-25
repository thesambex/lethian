#include "AssetCooker.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>

#include <nlohmann/json.hpp>

#include <Lethian/Core/Assets/Dds.hpp>
#include <Lethian/Core/Engine/GameMetaLoader.hpp>
#include <Lethian/Core/Filesystem/VirtualFileSystem.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include "ImageAsset.hpp"
#include "PakWritter.hpp"
#include "PathUtils.hpp"
#include "ShaderCompiler.hpp"

namespace
{
	constexpr int kCookVersion = 1;
	constexpr std::string_view kCacheName = "cook_cache.json";
	constexpr std::string_view kLegacyManifestName = "asset_cooker.json";
	constexpr std::string_view kTemporaryExtension = ".tmp";
	constexpr std::string_view kShaderExtension = ".slang";
	constexpr std::array<std::string_view, 3> kIgnoredExtensions = {".asset", ".aseprite", ".ase"};

	enum class AssetType
	{
		Copy,
		Image,
		Shader
	};

	struct CacheEntry
	{
		std::string source;
		std::string key;
	};

	using Cache = std::map<std::string, CacheEntry>;

	class Hash
	{
	public:
		void Add(std::span<const std::byte> data)
		{
			for (const std::byte value : data)
				m_Value = (m_Value ^ std::to_integer<std::uint64_t>(value)) * 0x100000001B3ull;
		}

		void Add(std::string_view text)
		{
			Add(std::as_bytes(std::span(text)));
			Add(std::as_bytes(std::span("", 1)));
		}

		[[nodiscard]] std::string GetText() const
		{
			return std::format("{:016x}", m_Value);
		}

	private:
		std::uint64_t m_Value = 0xCBF29CE484222325ull;
	};

	std::string ToLower(std::string text)
	{
		std::ranges::transform(text, text.begin(),
							   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
		return text;
	}

	leth::FileData ReadFile(const leth::IFileSource &source, const std::string &path)
	{
		auto file = source.Read(path);
		if (!file)
			throw std::runtime_error("failed to read the file");
		return std::move(*file);
	}

	Cache LoadCache(const std::filesystem::path &cookedDir)
	{
		Cache cache;
		std::ifstream input(cookedDir / kCacheName, std::ios::binary);
		if (!input)
			return cache;

		try
		{
			const auto json = nlohmann::json::parse(input);
			for (const auto &[output, entry] : json.at("outputs").items())
			{
				if (leth::VirtualFileSystem::Normalize(output) == output)
					cache[output] = {.source = entry.at("source"), .key = entry.at("key")};
			}
		}
		catch (const nlohmann::json::exception &)
		{
			LETH_LOG_WARN("[Cook] The cook cache is invalid, rebuilding everything.");
			cache.clear();
		}
		return cache;
	}

	void WriteFile(const std::filesystem::path &path, std::span<const std::byte> data)
	{
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		output.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
		output.close();
		if (output.fail())
			throw std::runtime_error("failed to write " + ToUtf8(path));
	}

	void SaveCache(const std::filesystem::path &cookedDir, const Cache &cache)
	{
		nlohmann::json outputs = nlohmann::json::object();
		for (const auto &[output, entry] : cache)
			outputs[output] = {{"source", entry.source}, {"key", entry.key}};

		const std::string text = nlohmann::json{{"outputs", std::move(outputs)}}.dump(1, '\t');
		WriteFile(cookedDir / kCacheName, std::as_bytes(std::span(text)));
	}

	class Cooker
	{
	public:
		Cooker(const Project &project, TargetPlatform platform, const leth::IFileSource &source)
			: m_Project(project), m_Platform(platform), m_CookedDir(GetCookedDir(project, platform)), m_Source(source),
			  m_Cache(LoadCache(m_CookedDir))
		{
		}

		[[nodiscard]] CookReport Run()
		{
			std::vector<std::string> paths = m_Source.GetPaths();
			std::ranges::sort(paths);

			Hash shaders;
			for (const std::string &path : paths)
			{
				if (path.ends_with(kShaderExtension))
				{
					shaders.Add(path);
					shaders.Add(ReadFile(m_Source, path).GetData());
				}
			}
			m_ShaderKey = shaders.GetText();
			m_Claimed.emplace(kCacheName, kCacheName);

			CookMeta();

			for (const std::string &path : paths)
			{
				try
				{
					CookFile(path);
				}
				catch (const std::exception &error)
				{
					m_Report.errors.push_back(path + ": " + error.what());
				}
			}

			RemoveOrphans();
			SaveCache(m_CookedDir, m_Cache);
			return std::move(m_Report);
		}

	private:
		void CookMeta()
		{
			const std::string output(leth::GameMetaLoader::FileName);
			const std::string source = ToUtf8(m_Project.file.filename());
			m_Claimed.emplace(output, source);
			m_Outputs.insert(output);

			const std::string text =
				nlohmann::json{
					{"name", m_Project.name},
					{"scene", m_Project.startScene},
					{"version", {m_Project.majorVersion, m_Project.minorVersion, m_Project.versionPatch}}}
					.dump();
			const auto data = std::as_bytes(std::span(text));

			Hash hash;
			hash.Add(data);

			if (!m_Project.startScene.empty() && !m_Source.Exists(m_Project.startScene))
				m_Report.errors.push_back(source + ": the scene was not found: " + m_Project.startScene);

			try
			{
				Store(output, source, hash.GetText(), [&](const std::filesystem::path &path) { WriteFile(path, data); });
			}
			catch (const std::exception &error)
			{
				m_Report.errors.push_back(output + ": " + error.what());
			}
		}

		void CookFile(const std::string &path)
		{
			if (path == kLegacyManifestName ||
				std::ranges::any_of(kIgnoredExtensions, [&](std::string_view extension) { return path.ends_with(extension); }))
				return;

			AssetType type = AssetType::Copy;
			std::string output = path;
			std::string stage;

			if (path.ends_with(kShaderExtension))
			{
				const auto shaderStage = GetShaderStage(path);
				if (!shaderStage)
					return;

				type = AssetType::Shader;
				stage = *shaderStage;
				output = path.substr(0, path.size() - kShaderExtension.size()) + ".spv";
			}
			else if (IsImagePath(path))
			{
				type = AssetType::Image;
				output = path.substr(0, path.rfind('.')) + ".dds";
			}

			const auto [claimed, isUnique] = m_Claimed.emplace(ToLower(output), path);
			if (!isUnique)
				throw std::runtime_error("produces the same file as " + claimed->second + " (" + output + ")");
			m_Outputs.insert(output);

			const leth::FileData file = ReadFile(m_Source, path);
			const ImageAsset image = type == AssetType::Image ? LoadImageAsset(m_Source, path) : ImageAsset{};
			const ImageCompression compression = image.GetCompression(m_Platform);

			Hash hash;
			hash.Add(std::format("{} {} {} {}", kCookVersion, static_cast<int>(type), static_cast<int>(compression),
								 image.isSrgb));
			hash.Add(type == AssetType::Shader ? m_ShaderKey : std::string());
			hash.Add(file.GetData());

			Store(output, path, hash.GetText(), [&](const std::filesystem::path &temporary) {
				if (type == AssetType::Shader)
					CookShader(path, stage, temporary);
				else if (type == AssetType::Image)
					WriteFile(temporary, leth::WriteDds(EncodeImage(file.GetData(), compression, image.isSrgb)));
				else
					WriteFile(temporary, file.GetData());
			});
		}

		void CookShader(const std::string &path, const std::string &stage, const std::filesystem::path &output) const
		{
			if (m_Platform == TargetPlatform::Ios)
				throw std::runtime_error("shaders cannot be compiled for ios yet");
			CompileShader(m_Project.dataDir / FromUtf8(path), stage, output);
		}

		template <typename Writer>
		void Store(const std::string &output, const std::string &source, const std::string &key, const Writer &write)
		{
			const std::filesystem::path target = m_CookedDir / FromUtf8(output);
			const auto cached = m_Cache.find(output);
			if (cached != m_Cache.end() && cached->second.key == key && cached->second.source == source &&
				std::filesystem::exists(target))
			{
				++m_Report.upToDateCount;
				return;
			}

			std::filesystem::create_directories(target.parent_path());
			std::filesystem::path temporary = target;
			temporary += kTemporaryExtension;

			try
			{
				write(temporary);
				std::filesystem::rename(temporary, target);
			}
			catch (...)
			{
				std::error_code ignored;
				std::filesystem::remove(temporary, ignored);
				throw;
			}

			m_Cache[output] = {.source = source, .key = key};
			++m_Report.cookedCount;
		}

		void RemoveOrphans()
		{
			for (auto entry = m_Cache.begin(); entry != m_Cache.end();)
			{
				if (m_Outputs.contains(entry->first))
				{
					++entry;
					continue;
				}

				std::error_code error;
				if (!m_Claimed.contains(ToLower(entry->first)))
					std::filesystem::remove(m_CookedDir / FromUtf8(entry->first), error);
				if (error)
				{
					m_Report.errors.push_back(entry->first + ": failed to remove the old file");
					++entry;
					continue;
				}

				entry = m_Cache.erase(entry);
				++m_Report.removedCount;
			}
		}

	private:
		const Project &m_Project;
		TargetPlatform m_Platform;
		std::filesystem::path m_CookedDir;
		const leth::IFileSource &m_Source;

		Cache m_Cache;
		std::string m_ShaderKey;
		std::map<std::string, std::string> m_Claimed;
		std::set<std::string> m_Outputs;
		CookReport m_Report;
	};

	PackResult Fail(std::string error)
	{
		return {.error = std::move(error)};
	}
} // namespace

std::filesystem::path GetCookedDir(const Project &project, TargetPlatform platform)
{
	return project.cookedDir / GetPlatformName(platform);
}

CookReport CookProject(const Project &project, TargetPlatform platform)
{
	CookReport report;
	try
	{
		const auto source = leth::WindowsStorage().OpenDirectory(project.dataDir);
		if (!source)
			throw std::runtime_error("failed to open the data folder");

		std::filesystem::create_directories(GetCookedDir(project, platform));
		report = Cooker(project, platform, *source).Run();
	}
	catch (const std::exception &error)
	{
		report.errors.push_back(error.what());
	}

	for (const std::string &error : report.errors)
		LETH_LOG_ERROR("[Cook] {}", error);
	return report;
}

PackResult PackAssets(const leth::IFileSource &source, const std::filesystem::path &output)
{
	try
	{
		std::vector<std::string> paths = source.GetPaths();
		std::erase_if(paths, [](const std::string &path) {
			return path == kCacheName || path.ends_with(kTemporaryExtension);
		});
		std::ranges::sort(paths);

		if (paths.empty())
			return Fail("There are no cooked assets to pack.");

		PackResult result;
		PakWritter writter;

		for (const std::string &path : paths)
		{
			const auto file = source.Read(path);
			if (!file)
				return Fail("Failed to read " + path);
			if (!writter.AddData(file->GetData(), path))
				return Fail("Failed to pack " + path);

			result.sourceSize += file->GetData().size();
		}

		std::filesystem::path temporary = output;
		temporary += kTemporaryExtension;

		std::error_code error;
		if (!writter.Write(temporary))
		{
			std::filesystem::remove(temporary, error);
			return Fail("Failed to write the package.");
		}

		std::filesystem::rename(temporary, output, error);
		if (error)
		{
			const std::string message = "Failed to replace the package: " + error.message();
			std::filesystem::remove(temporary, error);
			return Fail(message);
		}

		result.isSuccess = true;
		result.fileCount = paths.size();
		result.packedSize = std::filesystem::file_size(output, error);
		return result;
	}
	catch (const std::exception &exception)
	{
		return Fail(exception.what());
	}
}

PackResult PackProject(const Project &project, TargetPlatform platform, const std::filesystem::path &output)
{
	const auto source = leth::WindowsStorage().OpenDirectory(GetCookedDir(project, platform));
	return source ? PackAssets(*source, output) : Fail("Failed to open the cooked folder.");
}
