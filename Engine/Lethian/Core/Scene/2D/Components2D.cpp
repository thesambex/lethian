#include "Components2D.hpp"

#include <utility>

namespace leth
{
	std::uint32_t SpriteSheet2D::GetFrame() const
	{
		const SpriteClip *current = sheet && !clip.empty() ? sheet->FindClip(clip) : nullptr;
		return current ? current->GetFrame(time) : frame;
	}

	void SpriteSheet2D::Play(std::string name)
	{
		if (clip == name)
			return;

		clip = std::move(name);
		time = 0.f;
	}
} // namespace leth
