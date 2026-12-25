#include "AssetCooker.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

#include "PakWritter.hpp"

namespace
{
	constexpr std::string_view kManifestName = "asset_cooker.json";
	constexpr std::array<std::string_view, 3> kSourceExtensions = {".slang", ".aseprite", ".ase"};

	bool IsCookable(std::string_view path)
	{
		return path != kManifestName && std::ranges::none_of(kSourceExtensions, [&](std::string_view extension) {
				   return path.ends_with(extension);
			   });
	}

	CookResult Fail(std::string error)
	{
		return {.error = std::move(error)};
	}
} // namespace

CookResult CookAssets(const leth::IFileSource &source, const std::filesystem::path &output)
{
	try
	{
		std::vector<std::string> paths = source.GetPaths();
		std::erase_if(paths, [](const std::string &path) { return !IsCookable(path); });
		std::ranges::sort(paths);

		if (paths.empty())
			return Fail("No assets to cook.");

		CookResult result;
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
		temporary += ".tmp";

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
