#pragma once

#include <memory>
#include <optional>
#include <string>

#include "../CoreApi.hpp"
#include "../Scene/2D/Renderer2D.hpp"
#include "../Scene/2D/Scene2d.hpp"

namespace leth
{
	class ARHIDriver;
	class InputEvents;
	class VirtualFileSystem;

	class LETH_CORE_API GameInstance
	{
	public:
		GameInstance(const VirtualFileSystem &vfs, ARHIDriver &rhi, const InputEvents &input, const std::string &startScene);
		~GameInstance();

		GameInstance(const GameInstance &) = delete;
		GameInstance &operator=(const GameInstance &) = delete;

		void Update(float deltaTime);
		void Draw();
		void Draw(const Camera2D &camera);

		void ChangeScene(std::string path);

		[[nodiscard]] Scene2D *GetScene() const
		{
			return m_Scene.get();
		}

		[[nodiscard]] const std::string &GetScenePath() const
		{
			return m_ScenePath;
		}

		[[nodiscard]] const std::string &GetError() const
		{
			return m_Error;
		}

		[[nodiscard]] double GetElapsedTime() const
		{
			return m_ElapsedTime;
		}

	private:
		void LoadScene(const std::string &path);

	private:
		const VirtualFileSystem &m_Vfs;
		ARHIDriver &m_Rhi;
		const InputEvents &m_Input;

		Renderer2D m_Renderer;
		std::unique_ptr<Scene2D> m_Scene;

		std::string m_ScenePath;
		std::string m_Error;
		std::optional<std::string> m_NextScene;

		double m_ElapsedTime = 0.0;
	};
} // namespace leth
