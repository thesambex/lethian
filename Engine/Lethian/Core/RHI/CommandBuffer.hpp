#pragma once

namespace leth
{
	class CmdBuffer
	{
	public:
		virtual ~CmdBuffer() = default;

		virtual void Begin() = 0;
		virtual void End() = 0;
	};
} // namespace leth
