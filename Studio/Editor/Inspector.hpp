#pragma once

#include <functional>
#include <string>
#include <vector>

#include <entt/meta/meta.hpp>

#include <Lethian/Core/Reflection/Reflection.hpp>

namespace leth
{
	struct TileSet;
}

class Inspector
{
public:
	using AssetProvider = std::function<std::vector<std::string>(leth::PropertyHint hint)>;

	static constexpr const char *AssetPayload = "LETH_ASSET";

	void SetAssetProvider(AssetProvider provider);
	void SetClipSource(const leth::TileSet *tileSet);

	[[nodiscard]] bool DrawProperties(entt::meta_any object);

	template <typename Type> [[nodiscard]] bool Draw(Type &object)
	{
		return DrawProperties(entt::forward_as_meta(leth::Reflection::GetContext(), object));
	}

	[[nodiscard]] bool DrawAsset(const char *label, std::string &path, leth::PropertyHint hint);

private:
	[[nodiscard]] bool DrawValue(const char *label, entt::meta_any value, const leth::PropertyInfo &info);
	[[nodiscard]] bool DrawNumber(const char *label, entt::meta_any &value, const leth::PropertyInfo &info);
	[[nodiscard]] bool DrawString(const char *label, std::string &value, const leth::PropertyInfo &info);
	[[nodiscard]] bool DrawEnum(const char *label, entt::meta_any &value);
	[[nodiscard]] bool DrawList(const char *label, entt::meta_sequence_container list, const leth::PropertyInfo &info);
	[[nodiscard]] bool DrawObject(const char *label, entt::meta_any object);

private:
	AssetProvider m_AssetProvider;
	const leth::TileSet *m_ClipSource = nullptr;
};
