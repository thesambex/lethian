#include "GameInstance.hpp"

#include <algorithm>
#include <utility>

#include "../Assets/SceneLoader.hpp"

namespace
{
	constexpr float kMaxDeltaTime = 0.1f;
}

namespace leth
{
	GameInstance::GameInstance(const VirtualFileSystem &vfs, ARHIDriver &rhi, const InputEvents &input,
							   const std::string &startScene)
		: m_Vfs(vfs), m_Rhi(rhi), m_Input(input), m_Renderer(rhi)
	{
		if (startScene.empty())
			m_Error = "Game.json has no \"scene\".";
		else
			LoadScene(startScene);
	}

	GameInstance::~GameInstance() = default;

	void GameInstance::Update(float deltaTime)
	{
		deltaTime = std::min(deltaTime, kMaxDeltaTime);
		m_ElapsedTime += deltaTime;

		if (m_Scene)
		{
			m_Scene->Update(deltaTime);
			if (!m_Scene->GetScriptError().empty())
				m_Error = m_Scene->GetScriptError();

			if (auto next = m_Scene->TakeNextScene())
				m_NextScene = std::move(next);
		}

		if (const auto next = std::exchange(m_NextScene, std::nullopt))
			LoadScene(*next);
	}

	void GameInstance::Draw()
	{
		if (m_Scene)
			m_Scene->Draw(m_Renderer);
	}

	void GameInstance::Draw(const Camera2D &camera)
	{
		if (m_Scene)
			m_Scene->Draw(m_Renderer, camera);
	}

	void GameInstance::ChangeScene(std::string path)
	{
		m_NextScene = std::move(path);
	}

	void GameInstance::LoadScene(const std::string &path)
	{
		m_Error.clear();

		auto scene = SceneLoader::Load(m_Vfs, m_Rhi, m_Input, path, m_Error);
		if (!scene)
			return;

		m_Scene = std::move(scene);
		m_ScenePath = path;
	}
} // namespace leth
