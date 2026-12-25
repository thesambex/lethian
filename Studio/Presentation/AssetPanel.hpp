#pragma once

#include <optional>
#include <string>
#include <vector>

#include <ImageAsset.hpp>
#include <Project.hpp>

#include "PreviewTexture.hpp"

namespace leth
{
	class VirtualFileSystem;
	class VkRHIDriver;
} // namespace leth

struct AssetAction
{
	enum class Type
	{
		Open,
		CreateTileSet
	};

	Type type = Type::Open;
	std::string path;
};

class AssetPanel
{
public:
	AssetPanel(leth::VkRHIDriver &rhi, const leth::VirtualFileSystem &vfs);

	AssetPanel(const AssetPanel &) = delete;
	AssetPanel &operator=(const AssetPanel &) = delete;

	void Refresh(const Project *project);
	void Release();

	void DrawList(const char *title);
	[[nodiscard]] std::optional<AssetAction> TakeAction();

	[[nodiscard]] const std::vector<std::string> &GetAssets() const
	{
		return m_Assets;
	}

	[[nodiscard]] bool DrawProperties(const char *title, bool isBusy);

private:
	void Select(const std::string &path);
	[[nodiscard]] bool DrawImageProperties(bool isBusy);

private:
	std::filesystem::path m_DataDir;
	std::vector<std::string> m_Assets;

	std::string m_Selected;
	std::string m_Error;
	ImageAsset m_SavedAsset;
	ImageAsset m_Asset;

	PreviewTexture m_Preview;
	std::optional<AssetAction> m_Action;
};
