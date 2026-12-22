#pragma once
#include "CookedResources.hpp"

#include <HodEngine/Core/Reflection/ReflectionMacros.hpp>
#include <HodEngine/Core/Vector.hpp>
#include <HodEngine/GameSystems/Job/BackgroundScheduler.hpp>
#include <HodEngine/GameSystems/Resource/Resource.hpp>
#include <HodEngine/GameSystems/Resource/ResourceManager.hpp>
#include <HodEngine/GameSystems/Resource/SoftResourceRef.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

namespace hod
{
	/// @brief Keeps the threads of the BackgroundScheduler busy, each loading a resource whose loading doesn't end: what is asked for meanwhile stays in the
	/// queue, loaded by the threads waiting for it only, or in its order once some of them are let go
	class BlockedLoadingThreads
	{
	public:
		/// @param alreadyBusyCount the ones loading something already
		explicit BlockedLoadingThreads(CookedResources& resources, uint32_t alreadyBusyCount = 0)
		{
			_openCount = 0;
			_startedCount = 0;
			_blockers.Resize(BackgroundScheduler::GetInstance()->GetThreadCount() - alreadyBusyCount);
			for (SoftResourceRef<Blocker>& blocker : _blockers)
			{
				ResourceContainer container;
				blocker.SetUid(resources.Save(container));
				blocker.Preload();
			}
			std::unique_lock lock(_mutex);
			EXPECT_TRUE(_condition.wait_for(lock, std::chrono::seconds(10), [this]() { return _startedCount == _blockers.Size(); }));
		}

		~BlockedLoadingThreads()
		{
			Open(_blockers.Size());
		}

		BlockedLoadingThreads(const BlockedLoadingThreads&) = delete;
		BlockedLoadingThreads& operator=(const BlockedLoadingThreads&) = delete;

		/// @brief The first ones of them, back to the queue
		void Open(uint32_t count)
		{
			{
				std::scoped_lock lock(_mutex);
				_openCount = count;
			}
			_condition.notify_all();
		}

	private:
		class Blocker : public Resource
		{
			REFLECTED_CLASS(Blocker, Resource)

		public:
			bool Initialize(const ResourceContainer& /*resourceContainer*/) override
			{
				std::unique_lock lock(_mutex);
				const uint32_t   index = _startedCount++;
				_condition.notify_all();
				_condition.wait(lock, [index]() { return index < _openCount; });
				return true;
			}
		};

		Vector<SoftResourceRef<Blocker>> _blockers;

		static inline std::mutex              _mutex;
		static inline std::condition_variable _condition;
		static inline uint32_t                _startedCount = 0;
		static inline uint32_t                _openCount = 0;
	};

	inline void BlockedLoadingThreads::Blocker::FillReflectionDescriptorUser(ReflectionDescriptor& /*reflectionDescriptor*/) {}

	/// @brief The frames until something is true, as the application's loop
	/// @return false if it isn't after a while
	template<typename _Condition_>
	bool RunFramesUntil(_Condition_&& condition)
	{
		const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		while (condition() == false)
		{
			if (std::chrono::steady_clock::now() > end)
			{
				return false;
			}
			ResourceManager::GetInstance()->EndFrame();
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		return true;
	}
}
