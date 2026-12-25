#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <Lethian/Core/Scene/2D/Scene2d.hpp>

class SceneDocument
{
public:
	void Attach(leth::Scene2D *scene, const std::string &path, const std::filesystem::path &dataDir);
	void Detach();
	void Close();

	void MarkChanged();
	void Commit();
	void Revert();

	void Undo();
	void Redo();
	[[nodiscard]] bool Save(std::string &error);

	void Select(entt::entity entity);
	[[nodiscard]] entt::entity GetSelected() const;

	[[nodiscard]] std::string MakePath(std::string_view base, std::string_view extension) const;
	[[nodiscard]] static bool IsNative(std::string_view path);

	[[nodiscard]] leth::Scene2D *GetScene() const
	{
		return m_Scene;
	}

	[[nodiscard]] const std::string &GetPath() const
	{
		return m_Path;
	}

	[[nodiscard]] std::uint32_t GetRevision() const
	{
		return m_Revision;
	}

	[[nodiscard]] bool IsDirty() const
	{
		return m_IsDirty || m_IsChanged;
	}

	[[nodiscard]] bool CanUndo() const
	{
		return m_Current > 0 || m_IsChanged;
	}

	[[nodiscard]] bool CanRedo() const
	{
		return !m_IsChanged && m_Current + 1 < m_History.size();
	}

private:
	using Text = std::shared_ptr<const std::string>;

	struct Snapshot
	{
		Text scene;
		std::map<std::string, Text> files;
		std::size_t selection = 0;
	};

	[[nodiscard]] Snapshot TakeSnapshot() const;
	void Restore(const Snapshot &snapshot, const Snapshot *current);
	void Reset(Snapshot snapshot);
	void UpdateDirty();
	[[nodiscard]] std::size_t GetSelectionIndex() const;
	void SelectIndex(std::size_t index);

private:
	leth::Scene2D *m_Scene = nullptr;
	std::string m_Path;
	std::filesystem::path m_DataDir;

	std::vector<Snapshot> m_History;
	std::size_t m_Current = 0;
	Text m_SavedScene;
	std::map<std::string, Text> m_SavedFiles;

	entt::entity m_Selected = entt::null;
	std::uint32_t m_Revision = 0;
	bool m_IsChanged = false;
	bool m_IsDirty = false;
};
