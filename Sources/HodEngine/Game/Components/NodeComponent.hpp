#pragma once
#include "HodEngine/Game/Export.hpp"
#include "HodEngine/Game/Component.hpp"
#include <HodEngine/Math/Matrix4.hpp>

#include <cstdint>

namespace hod::inline game
{
	class HOD_GAME_API NodeComponent : public Component
	{
		REFLECTED_CLASS(NodeComponent, Component)

	public:

								NodeComponent() = default;
								NodeComponent(const NodeComponent&) = delete;
								NodeComponent(NodeComponent&&) = delete;
								~NodeComponent() override;

		void					operator=(const NodeComponent&) = delete;
		void					operator=(NodeComponent&&) = delete;

	public:

		const Matrix4&			GetLocalMatrix();
		/// @brief Its local matrix in its closest ancestor node's (the entities without a node in between skipped), computed once
		/// until it or one of them changes: a reference valid until then
		const Matrix4&			GetWorldMatrix();
		/// @brief The tick of its world (World::GetChangeTick) when its world matrix last changed, by itself or an ancestor, or when it
		/// was constructed: a consumer has it to synchronize when it is greater than the tick of its last synchronization
		uint64_t				GetChangedTick() const;

		void					OnAttached() override;
		void					OnParentChanged() override;
		void					OnConstruct() override;

	protected:

		virtual void			ComputeLocalMatrix(Matrix4& localMatrix) { localMatrix = Matrix4::Identity; }
		void					SetLocalMatrixDirty();

	private:

		/// @brief Its closest ancestor node (the entities without a node in between skipped), nullptr for none
		NodeComponent*			FindParentNode() const;
		/// @brief Its world's current tick, 0 out of a world
		uint64_t				GetCurrentTick() const;

		/// @brief Its world matrix and its descendants' are computed again, changed at the current tick
		void					InvalidateWorldMatrix();
		void					InvalidateWorldMatrix(uint64_t tick);
		/// @brief Of the nodes under its entity
		void					InvalidateWorldMatricesBelow();
		/// @brief Of the nodes under entity (its children's, theirs for a child without a node...)
		static void				InvalidateWorldMatricesBelow(Entity& entity, uint64_t tick);

	private:

		bool					_localMatrixDirty = true;
		/// @brief Never false while an ancestor node's is true (computing it computes theirs first)
		bool					_worldMatrixDirty = true;
		/// @brief An invalidation stops at a node invalidated already at the current tick: its descendants are too. Invalidated alone isn't
		/// enough, a consumer may have passed since (the tick advanced) without its matrix being read
		uint64_t				_changedTick = 0;
		Matrix4					_localMatrix = Matrix4::Identity;
		Matrix4					_worldMatrix = Matrix4::Identity;
	};
}
