#include "HodEngine/Core/Pch.hpp"
#include "HodEngine/Core/Thread/Thread.hpp"

#include <cstring>
#include <pthread.h>
#include <unistd.h>

namespace hod::inline core
{
	int priorities[Thread::Priority::Count] = {-1, 0, 1};

	thread_local Thread::Id localThreadId = Thread::InvalidId;

	/// @brief
	/// @return
	Thread::Id Thread::GetCurrentThreadId()
	{
		if (localThreadId == Thread::InvalidId)
		{
			localThreadId = pthread_self();
		}

		return localThreadId;
	}

	/// @brief
	struct Descriptor
	{
		Thread::Function _function;
		void*            _parameter;
		char             _name[16] = {}; // Terminated, however long the name; empty: not named
	};

	/// @brief
	/// @param descriptor
	/// @return
	void* ThreadFunctionInternal(void* param)
	{
		Descriptor* descriptor = static_cast<Descriptor*>(param);

		if (descriptor->_name[0] != '\0')
		{
			pthread_setname_np(pthread_self(), descriptor->_name);
		}

		Thread::Function function = descriptor->_function;
		void*            parameter = descriptor->_parameter;
		DefaultAllocator::GetInstance().Delete(descriptor);

		function(parameter);
		return nullptr; // Its exit code isn't read (see Join)
	}

	/// @brief
	/// @param function
	/// @param parameter
	/// @param priority
	/// @param name
	void Thread::Start(const Function& function, void* parameter, Priority /*priority*/, const char* name)
	{
		Descriptor* descriptor = DefaultAllocator::GetInstance().New<Descriptor>();
		descriptor->_function = function;
		descriptor->_parameter = parameter;
		if (name != nullptr)
		{
			std::strncpy(descriptor->_name, name, sizeof(descriptor->_name) - 1);
		}

		pthread_attr_t attributes;
		if (pthread_attr_init(&attributes) != 0)
		{
			// todo error
			return;
		}

		// todo set attributes

		if (pthread_create(&_id, &attributes, ThreadFunctionInternal, descriptor) != 0)
		{
			pthread_attr_destroy(&attributes);
			// todo error
			return;
		}

		if (pthread_attr_destroy(&attributes) != 0)
		{
			// todo error
		}
	}

	/// @brief
	void Thread::Join()
	{
		if (pthread_join(_id, nullptr) != 0)
		{
			// todo error
		}
	}

	/// @brief
	void ThisThread::Yield()
	{
		sched_yield();
	}

	/// @brief
	/// @param millisecond
	void ThisThread::Sleep(uint32_t millisecond)
	{
		usleep(millisecond * 1000);
	}

	/// @brief
	/// @param name
	void ThisThread::SetName(const char* name)
	{
		if (name == nullptr)
		{
			return;
		}

		char croppedName[16] = {}; // Terminated, however long the name
		std::strncpy(croppedName, name, sizeof(croppedName) - 1);
		pthread_setname_np(pthread_self(), croppedName);
	}
}
