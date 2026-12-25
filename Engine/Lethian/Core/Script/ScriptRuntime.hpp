#pragma once

#include <memory>
#include <string>
#include <string_view>

#include <entt/entity/registry.hpp>

namespace leth
{
	struct Camera2D;
	class InputEvents;

	class ScriptRuntime
	{
	public:
		ScriptRuntime(entt::registry &registry, Camera2D &camera, const InputEvents &input);
		~ScriptRuntime();

		ScriptRuntime(const ScriptRuntime &) = delete;
		ScriptRuntime &operator=(const ScriptRuntime &) = delete;

		[[nodiscard]] bool Add(entt::entity entity, std::string_view path, std::string_view source);
		void Update(float deltaTime);

		[[nodiscard]] const std::string &GetError() const;

	private:
		struct Impl;
		std::unique_ptr<Impl> m_Impl;
	};
} // namespace leth
