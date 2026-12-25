#include "GameMetaLoader.hpp"

#include <nlohmann/json.hpp>

#include "../Filesystem/FileSource.hpp"
#include "../Utils/Logger.hpp"

namespace leth
{
	std::optional<GameMeta> GameMetaLoader::Load(const IFileSource &source)
	{
		const auto file = source.Read(FileName);
		if (!file)
		{
			LETH_CORE_ERROR("[Engine] {} was not found.", FileName);
			return std::nullopt;
		}

		try
		{
			const auto json = nlohmann::json::parse(file->GetText());
			const auto &version = json.at("version");

			return GameMeta{.majorVersion = version.at(0).get<int>(),
							.minorVersion = version.at(1).get<int>(),
							.versionPatch = version.at(2).get<int>(),
							.name = json.at("name").get<std::string>(),
							.startScene = json.value("scene", std::string())};
		}
		catch (const nlohmann::json::exception &error)
		{
			LETH_CORE_ERROR("[Engine] Invalid {}: {}", FileName, error.what());
			return std::nullopt;
		}
	}
} // namespace leth
