#include "SceneDocument.hpp"

#include <algorithm>
#include <fstream>
#include <utility>

#include <Lethian/Core/Assets/SceneLoader.hpp>
#include <Lethian/Core/Assets/TileAssets.hpp>
#include <Lethian/Core/Utils/FileSystem.hpp>
#include <Lethian/Core/Utils/Logger.hpp>
#include <PathUtils.hpp>

namespace
{
	constexpr std::size_t kMaxHistory = 100;
	constexpr std::size_t kNoSelection = static_cast<std::size_t>(-1);

	std::shared_ptr<const std::string> Share(std::string text, const std::shared_ptr<const std::string> &previous)
	{
		return previous && *previous == text ? previous : std::make_shared<const std::string>(std::move(text));
	}

	bool WriteText(const std::filesystem::path &path, const std::string &text)
	{
		std::error_code error;
		std::filesystem::create_directories(path.parent_path(), error);

		std::filesystem::path temporary = path;
		temporary += ".tmp";

		std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
		output << text;
		output.close();
		if (!output.fail())
		{
			std::filesystem::rename(temporary, path, error);
			if (!error)
				return true;
		}

		std::filesystem::remove(temporary, error);
		return false;
	}

	std::shared_ptr<const std::string> ReadSaved(const std::filesystem::path &dataDir, const std::string &path)
	{
		const auto file = leth::FileSystem::ReadBinary(dataDir / FromUtf8(path));
		if (!file)
			return nullptr;

		const std::string_view text(reinterpret_cast<const char *>(file->data()), file->size());
		if (path.ends_with(leth::TileAssets::TileSetExtension))
		{
			const auto tileSet = leth::TileAssets::ReadTileSet(path, text);
			return tileSet ? std::make_shared<const std::string>(leth::TileAssets::WriteTileSet(*tileSet)) : nullptr;
		}

		const auto map = leth::TileAssets::ReadTileMap(path, text);
		return map ? std::make_shared<const std::string>(leth::TileAssets::WriteTileMap(*map)) : nullptr;
	}
} // namespace

bool SceneDocument::IsNative(std::string_view path)
{
	return path.ends_with(leth::TileAssets::TileSetExtension) || path.ends_with(leth::TileAssets::TileMapExtension);
}

void SceneDocument::Attach(leth::Scene2D *scene, const std::string &path, const std::filesystem::path &dataDir)
{
	const bool isSame = path == m_Path && dataDir == m_DataDir && !m_History.empty();
	const std::size_t selection = isSame ? m_History[m_Current].selection : kNoSelection;

	m_Scene = scene;
	m_Path = path;
	m_DataDir = dataDir;
	m_Selected = entt::null;
	m_IsChanged = false;
	++m_Revision;

	if (!scene)
	{
		if (!isSame)
		{
			m_History.clear();
			m_IsDirty = false;
		}
		return;
	}

	if (isSame && m_IsDirty)
	{
		Restore(m_History[m_Current], nullptr);
		return;
	}

	Snapshot snapshot = TakeSnapshot();
	if (!isSame || *snapshot.scene != *m_History[m_Current].scene ||
		std::ranges::any_of(snapshot.files, [this](const auto &file) {
			const auto known = m_History[m_Current].files.find(file.first);
			return known == m_History[m_Current].files.end() || *known->second != *file.second;
		}))
		Reset(std::move(snapshot));

	SelectIndex(selection);
}

void SceneDocument::Detach()
{
	if (!m_Scene)
		return;

	Commit();
	if (!m_History.empty())
		m_History[m_Current].selection = GetSelectionIndex();

	m_Scene = nullptr;
	m_Selected = entt::null;
	++m_Revision;
}

void SceneDocument::Close()
{
	Detach();
	m_History.clear();
	m_Current = 0;
	m_Path.clear();
	m_IsChanged = false;
	m_IsDirty = false;
}

void SceneDocument::MarkChanged()
{
	m_IsChanged = true;
	++m_Revision;
}

void SceneDocument::Commit()
{
	if (!m_IsChanged || !m_Scene)
		return;

	m_IsChanged = false;
	Snapshot snapshot = TakeSnapshot();

	for (auto &[path, text] : snapshot.files)
	{
		if (m_SavedFiles.contains(path))
			continue;

		Text saved = ReadSaved(m_DataDir, path);
		if (!saved)
			continue;
		if (*saved == *text)
			text = saved;

		m_SavedFiles.emplace(path, saved);
		for (Snapshot &previous : m_History)
			previous.files.emplace(path, saved);
	}

	const Snapshot &current = m_History[m_Current];
	if (snapshot.scene == current.scene && snapshot.files == current.files)
		return;

	m_History.resize(m_Current + 1);
	m_History.push_back(std::move(snapshot));
	if (m_History.size() > kMaxHistory)
		m_History.erase(m_History.begin());
	m_Current = m_History.size() - 1;
	UpdateDirty();
}

void SceneDocument::Revert()
{
	if (!m_Scene || m_History.empty())
		return;

	m_IsChanged = false;
	const std::size_t selection = GetSelectionIndex();
	Restore(m_History[m_Current], nullptr);
	SelectIndex(selection);
}

void SceneDocument::Undo()
{
	Commit();
	if (!m_Scene || m_Current == 0)
		return;

	const Snapshot &current = m_History[m_Current--];
	Restore(m_History[m_Current], &current);
	UpdateDirty();
}

void SceneDocument::Redo()
{
	Commit();
	if (!m_Scene || !CanRedo())
		return;

	const Snapshot &current = m_History[m_Current++];
	Restore(m_History[m_Current], &current);
	UpdateDirty();
}

bool SceneDocument::Save(std::string &error)
{
	Commit();
	if (m_History.empty())
		return true;

	const Snapshot &current = m_History[m_Current];
	for (const auto &[path, text] : current.files)
	{
		const auto saved = m_SavedFiles.find(path);
		if (saved != m_SavedFiles.end() && *saved->second == *text)
			continue;

		if (!WriteText(m_DataDir / FromUtf8(path), *text))
		{
			error = "Failed to save " + path;
			LETH_LOG_ERROR("[Studio] {}", error);
			UpdateDirty();
			return false;
		}
		m_SavedFiles[path] = text;
	}

	if (!m_SavedScene || *m_SavedScene != *current.scene)
	{
		if (!WriteText(m_DataDir / FromUtf8(m_Path), *current.scene))
		{
			error = "Failed to save " + m_Path;
			LETH_LOG_ERROR("[Studio] {}", error);
			UpdateDirty();
			return false;
		}
		m_SavedScene = current.scene;
	}

	UpdateDirty();
	return true;
}

void SceneDocument::Select(entt::entity entity)
{
	m_Selected = entity;
}

entt::entity SceneDocument::GetSelected() const
{
	return m_Scene && m_Scene->GetRegistry().valid(m_Selected) ? m_Selected : entt::entity{entt::null};
}

std::string SceneDocument::MakePath(std::string_view base, std::string_view extension) const
{
	const std::size_t nameStart = base.find_last_of('/') + 1;
	const std::size_t dot = base.rfind('.');
	const std::string stem(dot != std::string_view::npos && dot > nameStart ? base.substr(0, dot) : base);

	const auto isUsed = [this](const std::string &path) {
		std::error_code error;
		return (m_Scene && (m_Scene->GetTileSets().contains(path) || m_Scene->GetTileMaps().contains(path))) ||
			   std::filesystem::exists(m_DataDir / FromUtf8(path), error);
	};

	std::string path = stem + std::string(extension);
	for (int index = 2; isUsed(path); ++index)
		path = stem + "-" + std::to_string(index) + std::string(extension);
	return path;
}

SceneDocument::Snapshot SceneDocument::TakeSnapshot() const
{
	const Snapshot *previous = m_Current < m_History.size() ? &m_History[m_Current] : nullptr;
	const auto share = [previous](const std::string &path, std::string text) {
		if (!previous)
			return Share(std::move(text), nullptr);
		const auto file = previous->files.find(path);
		return Share(std::move(text), file != previous->files.end() ? file->second : nullptr);
	};

	Snapshot snapshot{.scene = Share(leth::SceneLoader::Write(*m_Scene), previous ? previous->scene : nullptr),
					  .selection = GetSelectionIndex()};
	for (const auto &[path, tileSet] : m_Scene->GetTileSets())
	{
		if (IsNative(path))
			snapshot.files[path] = share(path, leth::TileAssets::WriteTileSet(*tileSet));
	}
	for (const auto &[path, map] : m_Scene->GetTileMaps())
	{
		if (IsNative(path))
			snapshot.files[path] = share(path, leth::TileAssets::WriteTileMap(*map));
	}
	return snapshot;
}

void SceneDocument::Restore(const Snapshot &snapshot, const Snapshot *current)
{
	const auto isChanged = [current](const std::string &path, const Text &text) {
		if (!current)
			return true;
		const auto file = current->files.find(path);
		return file == current->files.end() || file->second != text;
	};

	if (current)
	{
		for (const auto &[path, text] : current->files)
		{
			if (!snapshot.files.contains(path))
				m_Scene->ForgetAsset(path);
		}
	}

	for (const auto &[path, text] : snapshot.files)
	{
		if (!path.ends_with(leth::TileAssets::TileSetExtension) || !isChanged(path, text))
			continue;
		if (auto tileSet = leth::TileAssets::ReadTileSet(path, *text))
			m_Scene->StoreTileSet(std::move(*tileSet));
	}
	for (const auto &[path, text] : snapshot.files)
	{
		if (!path.ends_with(leth::TileAssets::TileMapExtension) || !isChanged(path, text))
			continue;
		if (auto map = leth::TileAssets::ReadTileMap(path, *text))
			m_Scene->StoreTileMap(std::move(*map));
	}

	std::string error;
	if (!leth::SceneLoader::Read(*m_Scene, *snapshot.scene, error))
		LETH_LOG_ERROR("[Studio] Failed to restore the scene: {}", error);

	SelectIndex(snapshot.selection);
	++m_Revision;
}

void SceneDocument::Reset(Snapshot snapshot)
{
	m_SavedScene = snapshot.scene;
	m_SavedFiles = snapshot.files;
	m_History.clear();
	m_History.push_back(std::move(snapshot));
	m_Current = 0;
	m_IsDirty = false;
}

void SceneDocument::UpdateDirty()
{
	const Snapshot &current = m_History[m_Current];
	m_IsDirty = *current.scene != *m_SavedScene || std::ranges::any_of(current.files, [this](const auto &file) {
		const auto saved = m_SavedFiles.find(file.first);
		return saved == m_SavedFiles.end() || *saved->second != *file.second;
	});
}

std::size_t SceneDocument::GetSelectionIndex() const
{
	const auto &entities = m_Scene->GetEntities();
	const auto selected = std::ranges::find(entities, m_Selected);
	return selected != entities.end() ? static_cast<std::size_t>(selected - entities.begin()) : kNoSelection;
}

void SceneDocument::SelectIndex(std::size_t index)
{
	const auto &entities = m_Scene->GetEntities();
	m_Selected = index < entities.size() ? entities[index] : entt::entity{entt::null};
}
