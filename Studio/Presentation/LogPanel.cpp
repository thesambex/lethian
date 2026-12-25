#include "LogPanel.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

namespace
{
	constexpr const char *kLevelNames[] = {"Trace", "Debug", "Info", "Warning", "Error", "Critical"};
	constexpr ImVec4 kTraceColor(0.55f, 0.55f, 0.55f, 1.f);
	constexpr ImVec4 kInfoColor(0.85f, 0.85f, 0.85f, 1.f);
	constexpr ImVec4 kWarningColor(1.f, 0.8f, 0.35f, 1.f);
	constexpr ImVec4 kErrorColor(1.f, 0.4f, 0.4f, 1.f);
	constexpr float kLevelWidth = 110.f;
	constexpr float kFilterWidth = 220.f;

	const ImVec4 &GetColor(spdlog::level::level_enum level)
	{
		if (level >= spdlog::level::err)
			return kErrorColor;
		if (level == spdlog::level::warn)
			return kWarningColor;
		return level == spdlog::level::info ? kInfoColor : kTraceColor;
	}

	std::string ToText(const LogEntry &entry)
	{
		return "[" + entry.time + "] [" + kLevelNames[entry.level] + "] " + entry.logger + ": " + entry.text;
	}
} // namespace

LogPanel::LogPanel(std::shared_ptr<LogSink> sink) : m_Sink(std::move(sink))
{
}

void LogPanel::Draw(const char *title)
{
	Update();

	if (ImGui::Begin(title))
	{
		DrawToolbar();

		if (ImGui::BeginChild("Entries", ImVec2(0.f, 0.f), ImGuiChildFlags_Borders,
							  ImGuiWindowFlags_HorizontalScrollbar))
		{
			ImGuiListClipper clipper;
			clipper.Begin(static_cast<int>(m_Rows.size()));
			while (clipper.Step())
			{
				for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
				{
					ImGui::PushID(i);
					DrawRow(m_Rows[static_cast<std::size_t>(i)]);
					ImGui::PopID();
				}
			}

			if (m_IsAutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
				ImGui::SetScrollHereY(1.f);
		}
		ImGui::EndChild();
	}
	ImGui::End();
}

void LogPanel::DrawToolbar()
{
	if (ImGui::Button("Clear"))
		Clear();
	ImGui::SameLine();
	if (ImGui::Button("Copy"))
		CopyVisible();
	ImGui::SetItemTooltip("Copy the visible messages");
	ImGui::SameLine();
	ImGui::Checkbox("Auto-scroll", &m_IsAutoScroll);

	ImGui::SameLine();
	ImGui::SetNextItemWidth(kLevelWidth);
	if (ImGui::Combo("##Level", &m_MinLevel, kLevelNames, IM_COUNTOF(kLevelNames)))
		RebuildRows();
	ImGui::SetItemTooltip("Minimum level");

	ImGui::SameLine();
	ImGui::SetNextItemWidth(kFilterWidth);
	if (ImGui::InputTextWithHint("##Filter", "Filter (a,b,-c)", m_Filter.InputBuf, IM_COUNTOF(m_Filter.InputBuf)))
	{
		m_Filter.Build();
		RebuildRows();
	}

	ImGui::SameLine();
	ImGui::TextColored(m_WarningCount > 0 ? kWarningColor : kTraceColor, "%zu warning(s)", m_WarningCount);
	ImGui::SameLine();
	ImGui::TextColored(m_ErrorCount > 0 ? kErrorColor : kTraceColor, "%zu error(s)", m_ErrorCount);
}

void LogPanel::DrawRow(const Row &row)
{
	const LogEntry &entry = m_Entries[row.entry];

	ImGui::Selectable("##Row");
	if (ImGui::BeginPopupContextItem("RowMenu"))
	{
		if (ImGui::MenuItem("Copy message"))
			ImGui::SetClipboardText(ToText(entry).c_str());
		ImGui::EndPopup();
	}

	ImGui::SameLine(0.f, 0.f);
	ImGui::PushStyleColor(ImGuiCol_Text, GetColor(entry.level));
	if (row.begin == 0)
		ImGui::Text("[%s] %s: ", entry.time.c_str(), entry.logger.c_str());
	else
		ImGui::Text("%*s", static_cast<int>(entry.time.size() + entry.logger.size() + 5), "");
	ImGui::SameLine(0.f, 0.f);
	ImGui::TextUnformatted(entry.text.data() + row.begin, entry.text.data() + row.end);
	ImGui::PopStyleColor();
}

void LogPanel::Update()
{
	std::vector<LogEntry> entries = m_Sink->TakeEntries();
	if (entries.empty())
		return;

	const std::size_t first = m_Entries.size();
	m_Entries.insert(m_Entries.end(), std::make_move_iterator(entries.begin()), std::make_move_iterator(entries.end()));

	for (std::size_t i = first; i < m_Entries.size(); ++i)
	{
		if (m_Entries[i].level >= spdlog::level::err)
			++m_ErrorCount;
		else if (m_Entries[i].level == spdlog::level::warn)
			++m_WarningCount;
		AddRows(i);
	}

	if (m_Entries.size() > LogSink::MaxEntries)
	{
		m_Entries.erase(m_Entries.begin(), m_Entries.end() - LogSink::MaxEntries / 2);
		RebuildRows();
	}
}

void LogPanel::Clear()
{
	m_Entries.clear();
	m_Rows.clear();
	m_WarningCount = 0;
	m_ErrorCount = 0;
}

void LogPanel::AddRows(std::size_t entry)
{
	if (!IsVisible(m_Entries[entry]))
		return;

	const std::string &text = m_Entries[entry].text;
	std::size_t begin = 0;
	while (true)
	{
		const std::size_t end = std::min(text.find('\n', begin), text.size());
		m_Rows.push_back({.entry = entry, .begin = begin, .end = end});
		if (end == text.size())
			return;
		begin = end + 1;
	}
}

void LogPanel::RebuildRows()
{
	m_Rows.clear();
	for (std::size_t i = 0; i < m_Entries.size(); ++i)
		AddRows(i);
}

void LogPanel::CopyVisible() const
{
	std::string text;
	for (const LogEntry &entry : m_Entries)
	{
		if (IsVisible(entry))
			text += ToText(entry) + "\n";
	}
	ImGui::SetClipboardText(text.c_str());
}

bool LogPanel::IsVisible(const LogEntry &entry) const
{
	return entry.level >= m_MinLevel && m_Filter.PassFilter((entry.logger + ": " + entry.text).c_str());
}
