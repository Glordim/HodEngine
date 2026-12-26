#include "HodEngine/Editor/Pch.hpp"
#include "HodEngine/Editor/Build/DependencyWalk.hpp"

#include <algorithm>

namespace hod::inline editor
{
	namespace
	{
		/// @brief Adds uid to sorted, kept sorted: false if it is there already
		bool InsertSorted(Vector<UID>& sorted, const UID& uid)
		{
			const UID* begin = sorted.Data();
			const UID* end = begin + sorted.Size();
			const UID* found = std::lower_bound(begin, end, uid);
			if (found != end && *found == uid)
			{
				return false;
			}
			sorted.Insert(sorted.CBegin() + (found - begin), uid);
			return true;
		}
	}

	/// @brief
	/// @param roots
	/// @param visit
	/// @return
	uint32_t WalkDependencies(const Vector<DependencyLink>& roots, const std::function<bool(const DependencyLink& link, Vector<DependencyLink>& dependencies)>& visit)
	{
		// Marked when queued: the first link to each one is the one given to visit, once
		Vector<UID>            seen;
		Vector<DependencyLink> queue;
		auto                   enqueue = [&seen, &queue](const DependencyLink& link)
		{
			if (link._uid.IsValid() && InsertSorted(seen, link._uid))
			{
				queue.PushBack(link);
			}
		};
		for (const DependencyLink& root : roots)
		{
			enqueue(root);
		}

		Vector<DependencyLink> dependencies;
		for (uint32_t index = 0; index < queue.Size(); ++index)
		{
			dependencies.Clear();
			const DependencyLink link = queue[index]; // A copy: the queue grows
			if (visit(link, dependencies))
			{
				for (const DependencyLink& dependency : dependencies)
				{
					enqueue(dependency);
				}
			}
		}
		return queue.Size();
	}
}
