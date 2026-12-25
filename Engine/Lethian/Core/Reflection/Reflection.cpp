#include "Reflection.hpp"

#include <entt/meta/container.hpp>
#include <entt/meta/factory.hpp>
#include <entt/meta/pointer.hpp>

#include "../Scene/2D/Components2D.hpp"

namespace
{
	using leth::PropertyHint;
	using leth::PropertyInfo;

	constexpr float kUnlimited = 1e9f;

	template <typename Type> class Registrar
	{
	public:
		Registrar(entt::meta_ctx &context, const char *name) : m_Factory(context)
		{
			m_Factory.type(name);
		}

		template <auto Member> Registrar &Property(const char *name, const PropertyInfo &info = {})
		{
			m_Factory.template data<Member, entt::as_ref_t>(name).template custom<PropertyInfo>(info);
			return *this;
		}

		template <auto Value> Registrar &Enumerator(const char *name)
		{
			m_Factory.template data<Value>(name);
			return *this;
		}

	private:
		entt::meta_factory<Type> m_Factory;
	};

	template <typename Component>
	Registrar<Component> RegisterComponent(entt::meta_ctx &context, const char *name, bool isRemovable = true)
	{
		entt::meta_factory<Component>(context).template custom<leth::ComponentInfo>(
			leth::MakeComponentInfo<Component>(isRemovable));
		return Registrar<Component>(context, name);
	}

	void RegisterAssets(entt::meta_ctx &context)
	{
		Registrar<Vector2>(context, "Vector2").Property<&Vector2::x>("X").Property<&Vector2::y>("Y");
		Registrar<Rect2D>(context, "Rect2D")
			.Property<&Rect2D::position>("Position", {.min = 0.f, .max = kUnlimited})
			.Property<&Rect2D::size>("Size", {.min = 0.f, .max = kUnlimited});

		Registrar<leth::TextureSources>(context, "Texture sources")
			.Property<&leth::TextureSources::albedo>("Albedo", {.hint = PropertyHint::Image})
			.Property<&leth::TextureSources::normal>("Normal", {.hint = PropertyHint::Image})
			.Property<&leth::TextureSources::specular>("Specular", {.hint = PropertyHint::Image})
			.Property<&leth::TextureSources::emissive>("Emissive", {.hint = PropertyHint::Image});

		Registrar<leth::SpriteClip>(context, "Clip")
			.Property<&leth::SpriteClip::name>("Name")
			.Property<&leth::SpriteClip::first>("First frame", {.min = 0.f, .max = kUnlimited})
			.Property<&leth::SpriteClip::count>("Frame count", {.min = 1.f, .max = kUnlimited})
			.Property<&leth::SpriteClip::framesPerSecond>("FPS", {.speed = 0.1f, .min = 0.f, .max = 240.f})
			.Property<&leth::SpriteClip::isLooping>("Loop");

		Registrar<leth::TileSet>(context, "Tileset")
			.Property<&leth::TileSet::sources>("Sources")
			.Property<&leth::TileSet::tileWidth>("Tile width", {.min = 1.f, .max = 4096.f})
			.Property<&leth::TileSet::tileHeight>("Tile height", {.min = 1.f, .max = 4096.f})
			.Property<&leth::TileSet::margin>("Margin", {.min = 0.f, .max = 4096.f})
			.Property<&leth::TileSet::spacing>("Spacing", {.min = 0.f, .max = 4096.f})
			.Property<&leth::TileSet::clips>("Clips", {.isResizable = true});

		Registrar<leth::TileLayer>(context, "Tile layer")
			.Property<&leth::TileLayer::name>("Name")
			.Property<&leth::TileLayer::depth>("Depth")
			.Property<&leth::TileLayer::opacity>("Opacity", {.speed = 0.01f, .min = 0.f, .max = 1.f})
			.Property<&leth::TileLayer::isVisible>("Visible")
			.Property<&leth::TileLayer::isSolid>("Solid");

		Registrar<leth::TileMap>(context, "Tilemap data")
			.Property<&leth::TileMap::tileSets>("Tilesets")
			.Property<&leth::TileMap::layers>("Layers");
	}

	void RegisterComponents(entt::meta_ctx &context)
	{
		Registrar<leth::BodyType2D>(context, "Body type")
			.Enumerator<leth::BodyType2D::Static>("Static")
			.Enumerator<leth::BodyType2D::Kinematic>("Kinematic")
			.Enumerator<leth::BodyType2D::Dynamic>("Dynamic");

		RegisterComponent<leth::Name>(context, "Name", false).Property<&leth::Name::value>("Name");

		RegisterComponent<leth::Transform2D>(context, "Transform", false)
			.Property<&leth::Transform2D::position>("Position")
			.Property<&leth::Transform2D::rotation>("Rotation", {.hint = PropertyHint::Angle});

		RegisterComponent<leth::TileMap2D>(context, "Tilemap")
			.Property<&leth::TileMap2D::path>("Map", {.hint = PropertyHint::TileMap})
			.Property<&leth::TileMap2D::layer>("Layer")
			.Property<&leth::TileMap2D::map>("Data");

		RegisterComponent<leth::Sprite2D>(context, "Sprite")
			.Property<&leth::Sprite2D::sources>("Sources")
			.Property<&leth::Sprite2D::region>("Region")
			.Property<&leth::Sprite2D::size>("Size", {.min = 1.f, .max = kUnlimited})
			.Property<&leth::Sprite2D::color>("Color", {.hint = PropertyHint::Color})
			.Property<&leth::Sprite2D::layer>("Layer");

		RegisterComponent<leth::SpriteSheet2D>(context, "Sprite sheet")
			.Property<&leth::SpriteSheet2D::path>("Sheet", {.hint = PropertyHint::TileSet})
			.Property<&leth::SpriteSheet2D::clip>("Clip", {.hint = PropertyHint::Clip})
			.Property<&leth::SpriteSheet2D::frame>("Frame", {.speed = 0.1f, .min = 0.f, .max = kUnlimited});

		RegisterComponent<leth::BoxCollider2D>(context, "Collider")
			.Property<&leth::BoxCollider2D::size>("Size", {.min = 1.f, .max = kUnlimited})
			.Property<&leth::BoxCollider2D::offset>("Offset")
			.Property<&leth::BoxCollider2D::friction>("Friction", {.speed = 0.01f, .min = 0.f, .max = 10.f})
			.Property<&leth::BoxCollider2D::restitution>("Restitution", {.speed = 0.01f, .min = 0.f, .max = 1.f})
			.Property<&leth::BoxCollider2D::isTrigger>("Trigger");

		RegisterComponent<leth::RigidBody2D>(context, "Rigid body")
			.Property<&leth::RigidBody2D::type>("Type")
			.Property<&leth::RigidBody2D::velocity>("Velocity")
			.Property<&leth::RigidBody2D::gravityScale>("Gravity scale", {.speed = 0.01f})
			.Property<&leth::RigidBody2D::isRotationFixed>("Fixed rotation");

		RegisterComponent<leth::SceneTrigger2D>(context, "Change scene")
			.Property<&leth::SceneTrigger2D::scene>("Scene", {.hint = PropertyHint::Scene});

		RegisterComponent<leth::Script2D>(context, "Script")
			.Property<&leth::Script2D::path>("Script", {.hint = PropertyHint::Script});
	}

	entt::meta_ctx MakeContext()
	{
		entt::meta_ctx context;
		RegisterAssets(context);
		RegisterComponents(context);
		return context;
	}
} // namespace

namespace leth
{
	entt::meta_ctx &Reflection::GetContext()
	{
		static entt::meta_ctx context = MakeContext();
		return context;
	}
} // namespace leth
