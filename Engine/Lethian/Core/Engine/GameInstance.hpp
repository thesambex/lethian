#pragma once

#include "../CoreApi.hpp"

namespace leth
{
	class LETH_CORE_API GameInstance
	{
	public:
		GameInstance();
		~GameInstance();

		GameInstance(const GameInstance &) = delete;
		GameInstance &operator=(const GameInstance &) = delete;

		void Update(float deltaTime);

		[[nodiscard]] double GetElapsedTime() const
		{
			return m_ElapsedTime;
		}

	private:
		double m_ElapsedTime = 0.0;
	};
} // namespace leth
