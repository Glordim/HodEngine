#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/Components/NodeComponent.hpp"

#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitHide.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>

namespace hod::inline game
{
	DESCRIBE_REFLECTED_CLASS(NodeComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_FILE_TREE);
		// A base (of Node2dComponent...): not offered in the editor
		HOD_TRAIT(ReflectionTraitHide);
	}

	/// @brief The nodes under its entity have another parent node now (removed from its entity, or deleted with it)
	NodeComponent::~NodeComponent()
	{
		if (GetOwner() != nullptr)
		{
			InvalidateWorldMatricesBelow(*GetOwner());
		}
	}

	/// @brief The nodes under its entity have it as parent node now
	void NodeComponent::OnAttached()
	{
		InvalidateWorldMatricesBelow(*GetOwner());
	}

	/// @brief In another parent node's now (its descendants are notified too)
	void NodeComponent::OnParentChanged()
	{
		InvalidateWorldMatrix();
	}

	const Matrix4& NodeComponent::GetLocalMatrix()
	{
		if (_localMatrixDirty == true)
		{
			_localMatrixDirty = false;

			ComputeLocalMatrix(_localMatrix);
		}

		return _localMatrix;
	}

	const Matrix4& NodeComponent::GetWorldMatrix()
	{
		if (_worldMatrixDirty == true)
		{
			_worldMatrixDirty = false;

			_worldMatrix = GetLocalMatrix();
			Entity* parent = GetOwner() != nullptr ? GetOwner()->GetParent() : nullptr;
			while (parent != nullptr)
			{
				NodeComponent* parentNodeComponent = parent->GetComponent<NodeComponent>();
				if (parentNodeComponent != nullptr)
				{
					_worldMatrix = parentNodeComponent->GetWorldMatrix() * _worldMatrix;
					break;
				}
				parent = parent->GetParent();
			}
		}

		return _worldMatrix;
	}

	void NodeComponent::SetLocalMatrixDirty()
	{
		_localMatrixDirty = true;
		InvalidateWorldMatrix();
	}

	void NodeComponent::InvalidateWorldMatrix()
	{
		if (_worldMatrixDirty == true)
		{
			return; // Its descendants are already
		}
		_worldMatrixDirty = true;

		if (GetOwner() != nullptr)
		{
			InvalidateWorldMatricesBelow(*GetOwner());
		}
	}

	void NodeComponent::InvalidateWorldMatricesBelow(Entity& entity)
	{
		for (Entity* child : entity.GetChildren())
		{
			if (child == nullptr)
			{
				continue; // Destroyed (its WeakEntity is null)
			}
			NodeComponent* childNodeComponent = child->GetComponent<NodeComponent>();
			if (childNodeComponent != nullptr)
			{
				childNodeComponent->InvalidateWorldMatrix();
			}
			else
			{
				InvalidateWorldMatricesBelow(*child);
			}
		}
	}
}
