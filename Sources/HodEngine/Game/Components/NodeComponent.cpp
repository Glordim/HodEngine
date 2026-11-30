#include "HodEngine/Game/Pch.hpp"
#include "HodEngine/Game/Components/NodeComponent.hpp"

#include "HodEngine/Game/Entity.hpp"
#include "HodEngine/Game/Scene.hpp"
#include "HodEngine/Game/World.hpp"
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
		InvalidateWorldMatricesBelow();
	}

	/// @brief The nodes under its entity have it as parent node now
	void NodeComponent::OnAttached()
	{
		InvalidateWorldMatricesBelow();
	}

	/// @brief In another parent node's now (its descendants are notified too)
	void NodeComponent::OnParentChanged()
	{
		InvalidateWorldMatrix();
	}

	/// @brief Changed: its consumers place what they create for it on their next synchronization
	void NodeComponent::OnConstruct()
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
			NodeComponent* parentNode = FindParentNode();
			if (parentNode != nullptr)
			{
				_worldMatrix = parentNode->GetWorldMatrix() * _worldMatrix;
			}
		}

		return _worldMatrix;
	}

	uint64_t NodeComponent::GetChangedTick() const
	{
		return _changedTick;
	}

	void NodeComponent::SetLocalMatrixDirty()
	{
		_localMatrixDirty = true;
		InvalidateWorldMatrix();
	}

	NodeComponent* NodeComponent::FindParentNode() const
	{
		Entity* parent = GetOwner() != nullptr ? GetOwner()->GetParent() : nullptr;
		while (parent != nullptr)
		{
			NodeComponent* parentNode = parent->GetComponent<NodeComponent>();
			if (parentNode != nullptr)
			{
				return parentNode;
			}
			parent = parent->GetParent();
		}
		return nullptr;
	}

	uint64_t NodeComponent::GetCurrentTick() const
	{
		Entity* owner = GetOwner();
		Scene*  scene = owner != nullptr ? owner->GetScene() : nullptr;
		World*  world = scene != nullptr ? scene->GetWorld() : nullptr;
		return world != nullptr ? world->GetChangeTick() : 0;
	}

	void NodeComponent::InvalidateWorldMatrix()
	{
		InvalidateWorldMatrix(GetCurrentTick());
	}

	void NodeComponent::InvalidateWorldMatrix(uint64_t tick)
	{
		if (_worldMatrixDirty == true && _changedTick == tick)
		{
			return; // Its descendants are already
		}
		_worldMatrixDirty = true;
		_changedTick = tick;

		if (GetOwner() != nullptr)
		{
			InvalidateWorldMatricesBelow(*GetOwner(), tick);
		}
	}

	void NodeComponent::InvalidateWorldMatricesBelow()
	{
		if (GetOwner() != nullptr)
		{
			InvalidateWorldMatricesBelow(*GetOwner(), GetCurrentTick());
		}
	}

	void NodeComponent::InvalidateWorldMatricesBelow(Entity& entity, uint64_t tick)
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
				childNodeComponent->InvalidateWorldMatrix(tick);
			}
			else
			{
				InvalidateWorldMatricesBelow(*child, tick);
			}
		}
	}
}
