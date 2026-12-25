#pragma once

#include <filesystem>
#include <future>
#include <optional>
#include <string>

#include <AssetCooker.hpp>

class CookJob
{
public:
	void Start(const Project &project, TargetPlatform platform, std::optional<std::filesystem::path> package);
	[[nodiscard]] bool Update();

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
	struct Result
	{
		bool isSuccess;
		std::string status;
	};

	[[nodiscard]] static Result Run(const Project &project, TargetPlatform platform,
									const std::optional<std::filesystem::path> &package);

	std::future<Result> m_Task;
	std::string m_Status;
	bool m_IsFailed = false;
};
