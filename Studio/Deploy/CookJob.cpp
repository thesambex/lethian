#include <Lethian/Core/Utils/Logger.hpp>
#include <Lethian/Platforms/Windows/WindowsStorage.hpp>

#include <chrono>
#include <format>

#include "CookJob.hpp"

void CookJob::Start(const std::filesystem::path &dataDir, const std::filesystem::path &output)
{
	if (IsRunning())
		return;

	m_IsFailed = false;
	m_Status = "Cooking assets...";
	m_Task = std::async(std::launch::async, [dataDir, output]() -> CookResult {
		const auto source = leth::WindowsStorage().OpenDirectory(dataDir);
		if (!source)
			return {.error = "Failed to open the data folder."};
		return CookAssets(*source, output);
	});
}

void CookJob::Update()
{
	if (!IsRunning() || m_Task.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		return;

	const CookResult result = m_Task.get();
	m_IsFailed = !result.isSuccess;

	if (m_IsFailed)
	{
		m_Status = "Cook failed: " + result.error;
		LETH_LOG_ERROR("[Studio] {}", m_Status);
		return;
	}

	m_Status = std::format("Cooked {} file(s): {:.1f} KB -> {:.1f} KB", result.fileCount,
						   static_cast<double>(result.sourceSize) / 1024.0,
						   static_cast<double>(result.packedSize) / 1024.0);
	LETH_LOG_INFO("[Studio] {}", m_Status);
}
