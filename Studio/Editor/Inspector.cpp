#include "Inspector.hpp"

#include <algorithm>
#include <numbers>
#include <utility>

#include <entt/meta/container.hpp>
#include <entt/meta/pointer.hpp>
#include <entt/meta/resolve.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>

#include <Lethian/Core/Math/Vector2.hpp>
#include <Lethian/Core/Scene/2D/Tiles.hpp>

#include "SceneDocument.hpp"

namespace
{
	constexpr float kDegrees = 180.f / std::numbers::pi_v<float>;

	std::string GetItemLabel(entt::meta_any &item, std::size_t index)
	{
		std::string label;
		if (const auto *tileSet = item.try_cast<leth::TileSet>())
			label = tileSet->path;
		else if (const auto *layer = item.try_cast<leth::TileLayer>())
			label = layer->name;
		else if (const auto *clip = item.try_cast<leth::SpriteClip>())
			label = clip->name;

		return (label.empty() ? std::to_string(index) : label) + "###" + std::to_string(index);
	}

	bool IsReadOnly(entt::meta_any &object)
	{
		if (const auto *tileSet = object.try_cast<leth::TileSet>())
			return !SceneDocument::IsNative(tileSet->path);
		if (const auto *map = object.try_cast<leth::TileMap>())
			return !SceneDocument::IsNative(map->path);
		return false;
	}
} // namespace

void Inspector::SetAssetProvider(AssetProvider provider)
{
	m_AssetProvider = std::move(provider);
}

void Inspector::SetClipSource(const leth::TileSet *tileSet)
{
	m_ClipSource = tileSet;
}

bool Inspector::DrawProperties(entt::meta_any object)
{
	bool isChanged = false;
	for (auto &&[id, data] : object.type().data())
	{
		const leth::PropertyInfo *info = data.custom();
		ImGui::PushID(static_cast<int>(id));
		isChanged |= DrawValue(data.name().data(), data.get(object), info ? *info : leth::PropertyInfo{});
		ImGui::PopID();
	}
	return isChanged;
}

bool Inspector::DrawValue(const char *label, entt::meta_any value, const leth::PropertyInfo &info)
{
	if (!value)
		return false;

	if (value.type().is_pointer_like())
	{
		entt::meta_any target = *value;
		return target && DrawObject(label, target.as_ref());
	}

	if (auto *text = value.try_cast<std::string>())
		return DrawString(label, *text, info);
	if (auto *flag = value.try_cast<bool>())
		return ImGui::Checkbox(label, flag);
	if (value.type().is_enum())
		return DrawEnum(label, value);
	if (value.type().is_arithmetic() || value.try_cast<Vector2>())
		return DrawNumber(label, value, info);
	if (auto list = value.as_sequence_container())
		return DrawList(label, std::move(list), info);

	return DrawObject(label, value.as_ref());
}

bool Inspector::DrawNumber(const char *label, entt::meta_any &value, const leth::PropertyInfo &info)
{
	const bool isLimited = info.min < info.max;
	const ImGuiSliderFlags flags = isLimited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None;

	if (auto *vector = value.try_cast<Vector2>())
		return ImGui::DragFloat2(label, &vector->x, info.speed, info.min, info.max, "%.2f", flags);

	if (auto *number = value.try_cast<float>())
	{
		if (info.hint != leth::PropertyHint::Angle)
			return ImGui::DragFloat(label, number, info.speed, info.min, info.max, "%.3f", flags);

		float degrees = *number * kDegrees;
		if (!ImGui::DragFloat(label, &degrees, info.speed, 0.f, 0.f, "%.1f deg"))
			return false;
		*number = degrees / kDegrees;
		return true;
	}

	if (auto *number = value.try_cast<std::uint32_t>())
	{
		if (info.hint == leth::PropertyHint::Color)
		{
			ImVec4 color = ImGui::ColorConvertU32ToFloat4(*number);
			if (!ImGui::ColorEdit4(label, &color.x))
				return false;
			*number = ImGui::ColorConvertFloat4ToU32(color);
			return true;
		}

		const auto min = static_cast<std::uint32_t>(std::max(info.min, 0.f));
		const std::uint32_t max = isLimited ? static_cast<std::uint32_t>(info.max) : 0;
		return ImGui::DragScalar(label, ImGuiDataType_U32, number, info.speed * 0.25f, &min, isLimited ? &max : nullptr,
								 nullptr, flags);
	}

	if (auto *number = value.try_cast<int>())
		return ImGui::DragInt(label, number, info.speed * 0.1f, static_cast<int>(info.min), static_cast<int>(info.max),
							  "%d", flags);

	return false;
}

bool Inspector::DrawString(const char *label, std::string &value, const leth::PropertyInfo &info)
{
	if (info.hint == leth::PropertyHint::None)
		return ImGui::InputText(label, &value);

	if (info.hint != leth::PropertyHint::Clip)
		return DrawAsset(label, value, info.hint);

	bool isChanged = false;
	if (ImGui::BeginCombo(label, value.empty() ? "(none)" : value.c_str()))
	{
		if (ImGui::Selectable("(none)", value.empty()))
		{
			value.clear();
			isChanged = true;
		}

		for (std::size_t i = 0; m_ClipSource && i < m_ClipSource->clips.size(); ++i)
		{
			const leth::SpriteClip &clip = m_ClipSource->clips[i];
			ImGui::PushID(static_cast<int>(i));
			if (!clip.name.empty() && ImGui::Selectable(clip.name.c_str(), clip.name == value))
			{
				value = clip.name;
				isChanged = true;
			}
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	return isChanged;
}

bool Inspector::DrawAsset(const char *label, std::string &path, leth::PropertyHint hint)
{
	bool isChanged = false;
	if (ImGui::BeginCombo(label, path.empty() ? "(none)" : path.c_str()))
	{
		if (ImGui::Selectable("(none)", path.empty()) && !path.empty())
		{
			path.clear();
			isChanged = true;
		}

		for (const std::string &asset : m_AssetProvider ? m_AssetProvider(hint) : std::vector<std::string>())
		{
			if (ImGui::Selectable(asset.c_str(), asset == path) && asset != path)
			{
				path = asset;
				isChanged = true;
			}
		}
		ImGui::EndCombo();
	}

	if (ImGui::BeginDragDropTarget())
	{
		const ImGuiPayload *payload = ImGui::GetDragDropPayload();
		if (payload && payload->IsDataType(AssetPayload))
		{
			const std::string asset(static_cast<const char *>(payload->Data), static_cast<std::size_t>(payload->DataSize));
			const auto assets = m_AssetProvider ? m_AssetProvider(hint) : std::vector<std::string>();
			if (std::ranges::find(assets, asset) != assets.end() && ImGui::AcceptDragDropPayload(AssetPayload))
			{
				isChanged = asset != path;
				path = asset;
			}
		}
		ImGui::EndDragDropTarget();
	}
	return isChanged;
}

bool Inspector::DrawEnum(const char *label, entt::meta_any &value)
{
	const char *preview = "";
	for (auto &&[id, data] : value.type().data())
	{
		if (data.get(entt::meta_handle{}) == value)
			preview = data.name().data();
	}

	bool isChanged = false;
	if (ImGui::BeginCombo(label, preview))
	{
		for (auto &&[id, data] : value.type().data())
		{
			const entt::meta_any option = data.get(entt::meta_handle{});
			if (ImGui::Selectable(data.name().data(), option == value))
				isChanged = value.assign(option);
		}
		ImGui::EndCombo();
	}
	return isChanged;
}

bool Inspector::DrawList(const char *label, entt::meta_sequence_container list, const leth::PropertyInfo &info)
{
	if (!ImGui::TreeNode(label, "%s (%zu)", label, list.size()))
		return false;

	bool isChanged = false;
	std::size_t removed = list.size();

	for (std::size_t i = 0; i < list.size(); ++i)
	{
		entt::meta_any item = list[i];
		if (item.type().is_pointer_like())
			item = *item;
		if (!item)
			continue;

		ImGui::PushID(static_cast<int>(i));
		if (info.isResizable)
		{
			if (ImGui::SmallButton("x"))
				removed = i;
			ImGui::SameLine();
		}
		isChanged |= DrawObject(GetItemLabel(item, i).c_str(), item.as_ref());
		ImGui::PopID();
	}

	if (info.isResizable)
	{
		if (removed < list.size())
		{
			auto position = list.begin();
			for (std::size_t i = 0; i < removed; ++i)
				++position;
			list.erase(position);
			isChanged = true;
		}

		if (ImGui::SmallButton("+ Add"))
			isChanged |= list.resize(list.size() + 1);
	}

	ImGui::TreePop();
	return isChanged;
}

bool Inspector::DrawObject(const char *label, entt::meta_any object)
{
	const bool isReadOnly = IsReadOnly(object);
	if (!ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_SpanAvailWidth))
		return false;

	ImGui::BeginDisabled(isReadOnly);
	const bool isChanged = DrawProperties(std::move(object));
	ImGui::EndDisabled();
	ImGui::TreePop();
	return isChanged && !isReadOnly;
}
