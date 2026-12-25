#include "ScriptRuntime.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

#define SOL_ALL_SAFETIES_ON 1
#include <sol/sol.hpp>

#include "../Platform/Input.hpp"
#include "../Scene/2D/Camera2D.hpp"
#include "../Scene/2D/Components2D.hpp"
#include "../Utils/Logger.hpp"

namespace
{
	constexpr std::pair<const char *, leth::Key> kKeys[] = {
		{"A", leth::Key::A},
		{"B", leth::Key::B},
		{"C", leth::Key::C},
		{"D", leth::Key::D},
		{"E", leth::Key::E},
		{"F", leth::Key::F},
		{"G", leth::Key::G},
		{"H", leth::Key::H},
		{"I", leth::Key::I},
		{"J", leth::Key::J},
		{"K", leth::Key::K},
		{"L", leth::Key::L},
		{"M", leth::Key::M},
		{"N", leth::Key::N},
		{"O", leth::Key::O},
		{"P", leth::Key::P},
		{"Q", leth::Key::Q},
		{"R", leth::Key::R},
		{"S", leth::Key::S},
		{"T", leth::Key::T},
		{"U", leth::Key::U},
		{"V", leth::Key::V},
		{"W", leth::Key::W},
		{"X", leth::Key::X},
		{"Y", leth::Key::Y},
		{"Z", leth::Key::Z},
		{"Num0", leth::Key::Num0},
		{"Num1", leth::Key::Num1},
		{"Num2", leth::Key::Num2},
		{"Num3", leth::Key::Num3},
		{"Num4", leth::Key::Num4},
		{"Num5", leth::Key::Num5},
		{"Num6", leth::Key::Num6},
		{"Num7", leth::Key::Num7},
		{"Num8", leth::Key::Num8},
		{"Num9", leth::Key::Num9},
		{"F1", leth::Key::F1},
		{"F2", leth::Key::F2},
		{"F3", leth::Key::F3},
		{"F4", leth::Key::F4},
		{"F5", leth::Key::F5},
		{"F6", leth::Key::F6},
		{"F7", leth::Key::F7},
		{"F8", leth::Key::F8},
		{"F9", leth::Key::F9},
		{"F10", leth::Key::F10},
		{"F11", leth::Key::F11},
		{"F12", leth::Key::F12},
		{"Escape", leth::Key::Escape},
		{"Tab", leth::Key::Tab},
		{"CapsLock", leth::Key::CapsLock},
		{"Space", leth::Key::Space},
		{"Enter", leth::Key::Enter},
		{"Backspace", leth::Key::Backspace},
		{"LeftShift", leth::Key::LeftShift},
		{"RightShift", leth::Key::RightShift},
		{"LeftControl", leth::Key::LeftControl},
		{"RightControl", leth::Key::RightControl},
		{"LeftAlt", leth::Key::LeftAlt},
		{"RightAlt", leth::Key::RightAlt},
		{"LeftSuper", leth::Key::LeftSuper},
		{"RightSuper", leth::Key::RightSuper},
		{"Menu", leth::Key::Menu},
		{"Left", leth::Key::Left},
		{"Right", leth::Key::Right},
		{"Up", leth::Key::Up},
		{"Down", leth::Key::Down},
		{"Insert", leth::Key::Insert},
		{"Delete", leth::Key::Delete},
		{"Home", leth::Key::Home},
		{"End", leth::Key::End},
		{"PageUp", leth::Key::PageUp},
		{"PageDown", leth::Key::PageDown},
		{"Grave", leth::Key::Grave},
		{"Minus", leth::Key::Minus},
		{"Equal", leth::Key::Equal},
		{"LeftBracket", leth::Key::LeftBracket},
		{"RightBracket", leth::Key::RightBracket},
		{"Backslash", leth::Key::Backslash},
		{"Semicolon", leth::Key::Semicolon},
		{"Apostrophe", leth::Key::Apostrophe},
		{"Comma", leth::Key::Comma},
		{"Period", leth::Key::Period},
		{"Slash", leth::Key::Slash},
		{"IntlBackslash", leth::Key::IntlBackslash},
		{"IntlRo", leth::Key::IntlRo},
		{"ScrollLock", leth::Key::ScrollLock},
		{"Pause", leth::Key::Pause},
		{"NumLock", leth::Key::NumLock},
		{"Keypad0", leth::Key::Keypad0},
		{"Keypad1", leth::Key::Keypad1},
		{"Keypad2", leth::Key::Keypad2},
		{"Keypad3", leth::Key::Keypad3},
		{"Keypad4", leth::Key::Keypad4},
		{"Keypad5", leth::Key::Keypad5},
		{"Keypad6", leth::Key::Keypad6},
		{"Keypad7", leth::Key::Keypad7},
		{"Keypad8", leth::Key::Keypad8},
		{"Keypad9", leth::Key::Keypad9},
		{"KeypadDecimal", leth::Key::KeypadDecimal},
		{"KeypadSeparator", leth::Key::KeypadSeparator},
		{"KeypadAdd", leth::Key::KeypadAdd},
		{"KeypadSubtract", leth::Key::KeypadSubtract},
		{"KeypadMultiply", leth::Key::KeypadMultiply},
		{"KeypadDivide", leth::Key::KeypadDivide},
		{"KeypadEnter", leth::Key::KeypadEnter},
	};

	constexpr std::pair<const char *, leth::MouseButton> kMouseButtons[] = {
		{"Left", leth::MouseButton::Left},		 {"Right", leth::MouseButton::Right},
		{"Middle", leth::MouseButton::Middle},	 {"Back", leth::MouseButton::Back},
		{"Forward", leth::MouseButton::Forward},
	};

	constexpr std::pair<const char *, leth::GamepadButton> kGamepadButtons[] = {
		{"South", leth::GamepadButton::South},
		{"East", leth::GamepadButton::East},
		{"West", leth::GamepadButton::West},
		{"North", leth::GamepadButton::North},
		{"DpadUp", leth::GamepadButton::DpadUp},
		{"DpadDown", leth::GamepadButton::DpadDown},
		{"DpadLeft", leth::GamepadButton::DpadLeft},
		{"DpadRight", leth::GamepadButton::DpadRight},
		{"LeftShoulder", leth::GamepadButton::LeftShoulder},
		{"RightShoulder", leth::GamepadButton::RightShoulder},
		{"LeftStick", leth::GamepadButton::LeftStick},
		{"RightStick", leth::GamepadButton::RightStick},
		{"Start", leth::GamepadButton::Start},
		{"Select", leth::GamepadButton::Select},
		{"Guide", leth::GamepadButton::Guide},
		{"Touchpad", leth::GamepadButton::Touchpad},
	};

	struct ScriptButton
	{
		leth::InputButton value;
	};

	class ScriptEntity
	{
	public:
		ScriptEntity(entt::registry &registry, entt::entity entity) : m_Registry(&registry), m_Entity(entity)
		{
		}

		[[nodiscard]] Vector2 GetPosition() const
		{
			return Get<leth::Transform2D>("transform").position;
		}

		void SetPosition(Vector2 position)
		{
			Get<leth::Transform2D>("transform").position = position;
		}

		[[nodiscard]] float GetRotation() const
		{
			return Get<leth::Transform2D>("transform").rotation;
		}

		void SetRotation(float rotation)
		{
			Get<leth::Transform2D>("transform").rotation = rotation;
		}

		[[nodiscard]] Vector2 GetVelocity() const
		{
			return Get<leth::RigidBody2D>("body").velocity;
		}

		void SetVelocity(Vector2 velocity)
		{
			Get<leth::RigidBody2D>("body").velocity = velocity;
		}

		[[nodiscard]] std::string GetClip() const
		{
			return Get<leth::SpriteSheet2D>("sprite sheet").clip;
		}

		void SetClip(std::string clip)
		{
			Get<leth::SpriteSheet2D>("sprite sheet").Play(std::move(clip));
		}

		[[nodiscard]] std::uint32_t GetFrame() const
		{
			return Get<leth::SpriteSheet2D>("sprite sheet").GetFrame();
		}

		void SetFrame(std::uint32_t frame)
		{
			auto &sheet = Get<leth::SpriteSheet2D>("sprite sheet");
			sheet.clip.clear();
			sheet.frame = frame;
		}

	private:
		template <typename Component> [[nodiscard]] Component &Get(const char *name) const
		{
			if (!m_Registry->valid(m_Entity))
				throw std::runtime_error("the entity was destroyed");

			auto *component = m_Registry->try_get<Component>(m_Entity);
			if (!component)
				throw std::runtime_error(std::string("the entity has no ") + name);
			return *component;
		}

	private:
		entt::registry *m_Registry;
		entt::entity m_Entity;
	};

	struct ScriptInstance
	{
		entt::entity entity = entt::null;
		std::string path;
		sol::table self;
		bool isStarted = false;
		bool isFailed = false;
	};

	template <typename Value, std::size_t Count>
	void BindButtons(sol::state &lua, const char *name, const std::pair<const char *, Value> (&buttons)[Count])
	{
		sol::table table = lua.create_named_table(name);
		for (const auto &[key, value] : buttons)
			table[key] = ScriptButton{value};
	}

	void BindMath(sol::state &lua)
	{
		lua.new_usertype<Vector2>(
			"Vector2", sol::call_constructor, sol::factories([](float x, float y) { return Vector2{x, y}; }), "x",
			sol::readonly(&Vector2::x), "y", sol::readonly(&Vector2::y), sol::meta_function::addition,
			[](const Vector2 &a, const Vector2 &b) { return Vector2{a.x + b.x, a.y + b.y}; },
			sol::meta_function::subtraction,
			[](const Vector2 &a, const Vector2 &b) { return Vector2{a.x - b.x, a.y - b.y}; },
			sol::meta_function::multiplication,
			[](const Vector2 &vector, float scale) { return Vector2{vector.x * scale, vector.y * scale}; });
	}

	void BindInput(sol::state &lua, const leth::InputEvents &input)
	{
		lua.new_usertype<ScriptButton>("InputButton", sol::no_constructor);
		BindButtons(lua, "Key", kKeys);
		BindButtons(lua, "MouseButton", kMouseButtons);
		BindButtons(lua, "GamepadButton", kGamepadButtons);

		lua.new_enum("GamepadAxis", "LeftX", leth::GamepadAxis::LeftX, "LeftY", leth::GamepadAxis::LeftY, "RightX",
					 leth::GamepadAxis::RightX, "RightY", leth::GamepadAxis::RightY, "LeftTrigger",
					 leth::GamepadAxis::LeftTrigger, "RightTrigger", leth::GamepadAxis::RightTrigger);

		sol::table table = lua.create_named_table("Input");
		table["isDown"] = [&input](const ScriptButton &button, sol::optional<std::uint8_t> device) {
			return input.IsDown(button.value, device.value_or(0));
		};
		table["wasPressed"] = [&input](const ScriptButton &button, sol::optional<std::uint8_t> device) {
			return input.WasPressed(button.value, device.value_or(0));
		};
		table["wasReleased"] = [&input](const ScriptButton &button, sol::optional<std::uint8_t> device) {
			return input.WasReleased(button.value, device.value_or(0));
		};
		table["getAxis"] = [&input](leth::GamepadAxis axis, sol::optional<std::uint8_t> device) {
			return input.GetAxis(axis, device.value_or(0));
		};
		table["getMousePosition"] = [&input] { return input.GetMousePosition(); };
		table["getMouseWheel"] = [&input] { return input.GetMouseWheel(); };
	}

	void BindScene(sol::state &lua, leth::Camera2D &camera)
	{
		lua.new_usertype<ScriptEntity>(
			"Entity", sol::no_constructor, "position",
			sol::property(&ScriptEntity::GetPosition, &ScriptEntity::SetPosition), "rotation",
			sol::property(&ScriptEntity::GetRotation, &ScriptEntity::SetRotation), "velocity",
			sol::property(&ScriptEntity::GetVelocity, &ScriptEntity::SetVelocity), "clip",
			sol::property(&ScriptEntity::GetClip, &ScriptEntity::SetClip), "frame",
			sol::property(&ScriptEntity::GetFrame, &ScriptEntity::SetFrame));

		lua.new_usertype<leth::Camera2D>(
			"Camera2D", sol::no_constructor, "position",
			sol::property([](const leth::Camera2D &self) { return self.position; },
						  [](leth::Camera2D &self, const Vector2 &position) { self.position = position; }),
			"zoom",
			sol::property([](const leth::Camera2D &self) { return self.zoom; },
						  [](leth::Camera2D &self, float zoom) {
							  if (!(zoom > 0.f))
								  throw std::runtime_error("the zoom must be greater than zero");
							  self.zoom = zoom;
						  }));
		lua["Camera"] = &camera;
	}

	void BindLog(sol::state &lua)
	{
		lua["print"] = [](sol::this_state state, sol::variadic_args args) {
			std::string text;
			for (const auto &arg : args)
			{
				if (!text.empty())
					text += '\t';

				std::size_t size = 0;
				const char *value = luaL_tolstring(state, arg.stack_index(), &size);
				text.append(value, size);
				lua_pop(state, 1);
			}
			LETH_LOG_INFO("[Script] {}", text);
		};
	}
} // namespace

namespace leth
{
	struct ScriptRuntime::Impl
	{
		explicit Impl(entt::registry &registry) : registry(registry)
		{
		}

		void Fail(const std::string &path, const char *message)
		{
			error = "Script " + path + ": " + message;
			LETH_LOG_ERROR("[Script] {}", error);
		}

		template <typename... Args> bool Call(ScriptInstance &script, const char *name, Args... args)
		{
			const sol::object member = script.self.raw_get<sol::object>(name);
			if (!member.valid() || member.get_type() == sol::type::lua_nil)
				return true;

			if (member.get_type() != sol::type::function)
			{
				Fail(script.path, (std::string("\"") + name + "\" must be a function").c_str());
				return false;
			}

			const sol::protected_function function = member;
			const sol::protected_function_result result = function(script.self, args...);
			if (result.valid())
				return true;

			const sol::error failure = result;
			Fail(script.path, failure.what());
			return false;
		}

		entt::registry &registry;
		sol::state lua;
		std::vector<ScriptInstance> scripts;
		std::string error;
	};

	ScriptRuntime::ScriptRuntime(entt::registry &registry, Camera2D &camera, const InputEvents &input)
		: m_Impl(std::make_unique<Impl>(registry))
	{
		sol::state &lua = m_Impl->lua;
		lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table);
		lua["dofile"] = sol::lua_nil;
		lua["loadfile"] = sol::lua_nil;

		BindMath(lua);
		BindInput(lua, input);
		BindScene(lua, camera);
		BindLog(lua);
	}

	ScriptRuntime::~ScriptRuntime() = default;

	bool ScriptRuntime::Add(entt::entity entity, std::string_view path, std::string_view source)
	{
		std::string name(path);
		const sol::protected_function_result result =
			m_Impl->lua.safe_script(source, sol::script_pass_on_error, "@" + name, sol::load_mode::text);

		if (!result.valid())
		{
			const sol::error failure = result;
			m_Impl->Fail(name, failure.what());
			return false;
		}

		if (result.get_type() != sol::type::table)
		{
			m_Impl->Fail(name, "the script must return a table");
			return false;
		}

		sol::table self = result;
		self["entity"] = ScriptEntity(m_Impl->registry, entity);
		m_Impl->scripts.push_back({.entity = entity, .path = std::move(name), .self = std::move(self)});
		return true;
	}

	void ScriptRuntime::Update(float deltaTime)
	{
		std::erase_if(m_Impl->scripts, [this](const ScriptInstance &script) {
			return script.isFailed || !m_Impl->registry.valid(script.entity);
		});

		for (ScriptInstance &script : m_Impl->scripts)
		{
			if (!script.isStarted)
			{
				script.isStarted = true;
				script.isFailed = !m_Impl->Call(script, "start");
			}

			if (!script.isFailed)
				script.isFailed = !m_Impl->Call(script, "update", deltaTime);
		}
	}

	const std::string &ScriptRuntime::GetError() const
	{
		return m_Impl->error;
	}
} // namespace leth
