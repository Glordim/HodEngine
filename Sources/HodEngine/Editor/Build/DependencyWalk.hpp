#pragma once
#include "HodEngine/Editor/Export.hpp"

#include <HodEngine/Core/String.hpp>
#include <HodEngine/Core/UID.hpp>
#include <HodEngine/Core/Vector.hpp>

#include <cstdint>
#include <functional>

namespace hod::inline editor
{
	/// @brief A UID to visit and what led to it (a project settings file, an asset), as the messages name it
	struct DependencyLink
	{
		UID    _uid;
		String _referrer;
	};

	/// @brief Visits once each the UIDs reachable from roots (see ResourceContainer::GetMandatoryDependencies), breadth first, in the roots' order:
	/// what an application build cooks (see ApplicationBuild). Invalid UIDs left out
	/// @param visit Given a UID and the first link to it: false if it can't be visited (not in the project, not cooked: nothing followed from it),
	/// otherwise the links to its dependencies, the mandatory and the soft ones alike, each followed once
	/// @return The count of the UIDs visited, those that couldn't be included
	HOD_EDITOR_API uint32_t WalkDependencies(const Vector<DependencyLink>& roots, const std::function<bool(const DependencyLink& link, Vector<DependencyLink>& dependencies)>& visit);
}
