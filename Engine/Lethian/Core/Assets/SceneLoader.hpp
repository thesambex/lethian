#pragma once

#include <memory>
#include <string>
#include <string_view>

#include <entt/entity/fwd.hpp>

#include "../CoreApi.hpp"

namespace leth
{
	class ARHIDriver;
	class InputEvents;
	class Scene2D;
	class VirtualFileSystem;

	class LETH_CORE_API SceneLoader
	{
	public:
		[[nodiscard]] static std::unique_ptr<Scene2D> Load(const VirtualFileSystem &vfs, ARHIDriver &rhi,
														   const InputEvents &input, std::string_view path,
														   std::string &error);

		[[nodiscard]] static bool Read(Scene2D &scene, std::string_view text, std::string &error);
		[[nodiscard]] static std::string Write(Scene2D &scene);
		static entt::entity CopyEntity(Scene2D &scene, entt::entity entity);
	};
} // namespace leth
