#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include <imgui.h>

#include "../Editor/LogSink.hpp"

class LogPanel
{
public:
	explicit LogPanel(std::shared_ptr<LogSink> sink);

	void Draw(const char *title);

private:
	struct Row
	{
		std::size_t entry = 0;
		std::size_t begin = 0;
		std::size_t end = 0;
	};

	void Update();
	void Clear();
	void AddRows(std::size_t entry);
	void RebuildRows();
	void CopyVisible() const;
	[[nodiscard]] bool IsVisible(const LogEntry &entry) const;

	void DrawToolbar();
	void DrawRow(const Row &row);

private:
	std::shared_ptr<LogSink> m_Sink;
	std::vector<LogEntry> m_Entries;
	std::vector<Row> m_Rows;
	std::size_t m_WarningCount = 0;
	std::size_t m_ErrorCount = 0;

	ImGuiTextFilter m_Filter;
	int m_MinLevel = spdlog::level::trace;
	bool m_IsAutoScroll = true;
};
