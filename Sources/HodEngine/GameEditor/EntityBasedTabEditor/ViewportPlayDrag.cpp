#include "HodEngine/GameEditor/Pch.hpp"
#include "HodEngine/GameEditor/EntityBasedTabEditor/ViewportPlayDrag.hpp"

#include <algorithm>

namespace hod::inline editor
{
	namespace
	{
		struct PlayDragInstance
		{
			const void*                 _viewport = nullptr;
			const ViewportPlayDragType* _type = nullptr;
			const game::World*          _world = nullptr;
			ViewportPlayDrag*           _drag = nullptr;
		};

		Vector<const ViewportPlayDragType*>& PlayDragTypes()
		{
			static Vector<const ViewportPlayDragType*> types;
			return types;
		}

		Vector<PlayDragInstance>& PlayDragInstances()
		{
			static Vector<PlayDragInstance> instances;
			return instances;
		}
	}

	/// @brief
	/// @param type
	/// @return
	bool ViewportPlayDragRegistry::Register(const ViewportPlayDragType& type)
	{
		if (std::find(PlayDragTypes().Begin(), PlayDragTypes().End(), &type) != PlayDragTypes().End())
		{
			OUTPUT_ERROR("ViewportPlayDragRegistry: '{}' is registered already", type._name);
			return false;
		}
		PlayDragTypes().PushBack(&type);
		return true;
	}

	/// @brief
	/// @param type
	void ViewportPlayDragRegistry::Unregister(const ViewportPlayDragType& type)
	{
		for (auto it = PlayDragInstances().Begin(); it != PlayDragInstances().End();)
		{
			if (it->_type == &type)
			{
				DefaultAllocator::GetInstance().Delete(it->_drag);
				it = PlayDragInstances().Erase(it);
			}
			else
			{
				++it;
			}
		}

		auto it = std::find(PlayDragTypes().Begin(), PlayDragTypes().End(), &type);
		if (it != PlayDragTypes().End())
		{
			PlayDragTypes().Erase(it);
		}
	}

	/// @brief
	/// @param viewport
	/// @param world
	/// @param position
	/// @return
	bool ViewportPlayDragRegistry::Begin(const void* viewport, game::World& world, const Vector2& position)
	{
		End(viewport);
		for (const ViewportPlayDragType* type : PlayDragTypes())
		{
			ViewportPlayDrag* drag = type->_begin(world, position);
			if (drag != nullptr)
			{
				PlayDragInstances().PushBack({viewport, type, &world, drag});
				return true;
			}
		}
		return false;
	}

	/// @brief
	/// @param viewport
	/// @return
	ViewportPlayDrag* ViewportPlayDragRegistry::Get(const void* viewport)
	{
		for (const PlayDragInstance& instance : PlayDragInstances())
		{
			if (instance._viewport == viewport)
			{
				return instance._drag;
			}
		}
		return nullptr;
	}

	/// @brief
	/// @param viewport
	void ViewportPlayDragRegistry::End(const void* viewport)
	{
		for (auto it = PlayDragInstances().Begin(); it != PlayDragInstances().End(); ++it)
		{
			if (it->_viewport == viewport)
			{
				ViewportPlayDrag* drag = it->_drag;
				PlayDragInstances().Erase(it);
				DefaultAllocator::GetInstance().Delete(drag);
				return;
			}
		}
	}

	/// @brief
	/// @param world
	void ViewportPlayDragRegistry::EndDragsOf(const game::World& world)
	{
		for (auto it = PlayDragInstances().Begin(); it != PlayDragInstances().End();)
		{
			if (it->_world == &world)
			{
				ViewportPlayDrag* drag = it->_drag;
				it = PlayDragInstances().Erase(it);
				DefaultAllocator::GetInstance().Delete(drag);
			}
			else
			{
				++it;
			}
		}
	}
}
