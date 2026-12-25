#include <iostream>
#include <fstream>
#include <iterator>
#include <string>

#include <nlohmann/json.hpp>

#include <Lethian/Core/Utils/Logger.hpp>

#include "AssetCooker.hpp"
#include "PakWritter.hpp"

namespace
{
	std::filesystem::path PathFromUtf8(const std::string &utf8)
	{
		const auto *begin = reinterpret_cast<const char8_t *>(utf8.data());
		return std::filesystem::path(std::u8string(begin, begin + utf8.size()));
	}
} // namespace

int main(int argc, char *argv[])
{
	const char *inputFileArg = nullptr;
	const char *outputFileArg = nullptr;
	const char *platformArg = "windows";

	for (int i = 1; i < argc; i++)
	{
		if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc)
		{
			inputFileArg = argv[++i];
		}
		else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc)
		{
			outputFileArg = argv[++i];
		}
		else if (std::strcmp(argv[i], "-p") == 0 && i + 1 < argc)
		{
			platformArg = argv[++i];
		}
	}

	if (!inputFileArg || !outputFileArg)
		return EXIT_FAILURE;

	std::filesystem::path inputFilePath(inputFileArg);

	if (std::filesystem::is_directory(inputFilePath) || inputFilePath.filename() == "Game.json")
	{
		leth::Logger::Initialize();

		const auto platform = FindPlatform(platformArg);
		if (!platform)
		{
			std::cerr << "Unknown platform: " << platformArg << '\n';
			return EXIT_FAILURE;
		}

		std::string error;
		const auto project = LoadProject(inputFilePath, error);
		if (!project)
		{
			std::cerr << error << '\n';
			return EXIT_FAILURE;
		}

		const CookReport report = CookProject(*project, *platform);
		if (!report.errors.empty())
			return EXIT_FAILURE;

		const PackResult result = PackProject(*project, *platform, outputFileArg);
		if (!result.isSuccess)
		{
			std::cerr << result.error << '\n';
			return EXIT_FAILURE;
		}

		std::cout << report.cookedCount << " file(s) cooked, " << report.upToDateCount << " up to date, "
				  << result.fileCount << " packed.\n";
		return EXIT_SUCCESS;
	}

	PakWritter pakWritter;
	bool isSuccess = true;

	std::filesystem::path basePath = inputFilePath.parent_path();

	// ----	Parse asset_cooker ----
	std::ifstream inputFile(inputFilePath, std::ios::binary);
	if (!inputFile)
	{
		std::cerr << "Failed to read input file." << std::endl;
		return EXIT_FAILURE;
	}

	std::string jsonText(std::istreambuf_iterator<char>(inputFile), {});
	// UTF-8 BOM is common on Windows and is not valid JSON input.
	if (jsonText.size() >= 3 && static_cast<unsigned char>(jsonText[0]) == 0xEF &&
		static_cast<unsigned char>(jsonText[1]) == 0xBB && static_cast<unsigned char>(jsonText[2]) == 0xBF)
		jsonText.erase(0, 3);

	nlohmann::json json;
	try
	{
		json = nlohmann::json::parse(jsonText);
	}
	catch (const nlohmann::json::parse_error &e)
	{
		std::cerr << "Failed to parse input file: " << e.what() << '\n';
		return EXIT_FAILURE;
	}

	if (!json.is_array())
	{
		std::cerr << "Expected a JSON array at root.\n";
		return EXIT_FAILURE;
	}

	for (const auto &item : json)
	{
		if (!item.contains("src") || !item["src"].is_string())
		{
			std::cerr << "Missing or invalid 'src' field.\n";
			isSuccess = false;
			continue;
		}

		if (!item.contains("dest") || !item["dest"].is_string())
		{
			std::cerr << "Missing or invalid 'dest' field.\n";
			isSuccess = false;
			continue;
		}

		std::filesystem::path srcPath = PathFromUtf8(item["src"].get_ref<const std::string &>());
		std::filesystem::path destPath = PathFromUtf8(item["dest"].get_ref<const std::string &>());

		if (srcPath.is_absolute())
		{
			std::cerr << "src must be a relative path: " << srcPath << '\n';
			isSuccess = false;
			continue;
		}

		if (destPath.is_absolute())
		{
			std::cerr << "dest must be a relative path: " << destPath << '\n';
			isSuccess = false;
			continue;
		}

		std::filesystem::path inPath = (basePath / srcPath).lexically_normal();
		std::filesystem::path outPath = destPath.lexically_normal();

		isSuccess = pakWritter.AddFile(inPath, outPath) && isSuccess;
	}

	if (!isSuccess || !pakWritter.Write(outputFileArg))
		return EXIT_FAILURE;

	return EXIT_SUCCESS;
}
