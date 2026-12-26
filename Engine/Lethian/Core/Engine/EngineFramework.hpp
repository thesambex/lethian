#pragma once

#include <string>
#include <memory>
#include <vector>

#include "../Config/ConfigProvider.hpp"
#include "../CoreApi.hpp"
#include "../Filesystem/VirtualFileSystem.hpp"
#include "../Platform/Input.hpp"

namespace leth
{
	struct GameMeta
	{
		int majorVersion;
		int minorVersion;
		int versionPatch;
		std::string name;
		std::string startScene;
	};

	class LETH_CORE_API GameMetaCtx
	{
	public:
		GameMetaCtx() = default;
		GameMetaCtx(const GameMetaCtx &) = delete;
		GameMetaCtx &operator=(const GameMetaCtx &) = delete;
		GameMetaCtx(GameMetaCtx &&) = delete;
		GameMetaCtx &operator=(GameMetaCtx &&) = delete;

		[[nodiscard]] static GameMetaCtx &Get()
		{
			static GameMetaCtx ctx;
			return ctx;
		}

		GameMeta meta{};
	};

	class LETH_CORE_API AEngineFramework
	{
	public:
		AEngineFramework(const GameMeta &meta, ConfigProvider config);
		virtual ~AEngineFramework();

		[[nodiscard]] bool Initialize();
		[[nodiscard]] int Run();

	protected:
		virtual void OnStart() = 0;
		virtual void OnShutdown() = 0;
		virtual void OnUpdate() = 0;

	protected:
		ConfigProvider config;
		VirtualFileSystem vfs;
		InputEvents input;
		std::vector<std::unique_ptr<IInputSource>> inputSources;
		std::unique_ptr<class ADisplay> display;
		std::unique_ptr<class ARHIDriver> rhi;

	private:
		void Tick();

	private:
		bool m_IsInitialized = false, m_IsRunning = false, m_IsRenderFailed = false;
	};
} // namespace leth
