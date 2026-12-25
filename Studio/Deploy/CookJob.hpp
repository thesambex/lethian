#pragma once

#include <filesystem>
#include <future>
#include <string>

#include <AssetCooker.hpp>

class CookJob
{
public:
	void Start(const std::filesystem::path &dataDir, const std::filesystem::path &output);
	void Update();

	[[nodiscard]] bool IsRunning() const
	{
		return m_Task.valid();
	}

	[[nodiscard]] bool IsFailed() const
	{
		return m_IsFailed;
	}

	[[nodiscard]] const std::string &GetStatus() const
	{
		return m_Status;
	}

private:
	std::future<CookResult> m_Task;
	std::string m_Status;
	bool m_IsFailed = false;
};
