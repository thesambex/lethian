#include <Lethian/Core/Utils/Logger.hpp>

#include <chrono>
#include <format>
#include <utility>

#include "CookJob.hpp"

void CookJob::Start(const Project &project, TargetPlatform platform, std::optional<std::filesystem::path> package)
{
	if (IsRunning())
		return;

	m_IsFailed = false;
	m_Status = "Cooking assets...";
	m_Task = std::async(std::launch::async, [project, platform, package = std::move(package)] {
		return Run(project, platform, package);
	});
}

bool CookJob::Update()
{
	if (!IsRunning() || m_Task.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		return false;

	Result result = m_Task.get();
	m_IsFailed = !result.isSuccess;
	m_Status = std::move(result.status);

	if (m_IsFailed)
		LETH_LOG_ERROR("[Studio] {}", m_Status);
	else
		LETH_LOG_INFO("[Studio] {}", m_Status);

	return true;
}

CookJob::Result CookJob::Run(const Project &project, TargetPlatform platform,
							 const std::optional<std::filesystem::path> &package)
{
	const CookReport report = CookProject(project, platform);
	if (!report.errors.empty())
	{
		const std::string &first = report.errors.front();
		return {false, std::format("Cook failed with {} error(s): {}", report.errors.size(), first.substr(0, first.find('\n')))};
	}

	std::string status = std::format("Cooked {} file(s), {} up to date", report.cookedCount, report.upToDateCount);
	if (!package)
		return {true, std::move(status)};

	const PackResult packed = PackProject(project, platform, *package);
	if (!packed.isSuccess)
		return {false, "Pack failed: " + packed.error};

	status += std::format(" | Packed {} file(s): {:.1f} KB -> {:.1f} KB", packed.fileCount,
						  static_cast<double>(packed.sourceSize) / 1024.0, static_cast<double>(packed.packedSize) / 1024.0);
	return {true, std::move(status)};
}
