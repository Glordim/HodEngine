#pragma once
#include "HodEngine/Game/Export.hpp"
#include "HodEngine/Game/Component.hpp"
#include <HodEngine/Math/Matrix4.hpp>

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

		void					OnAttached() override;
		void					OnParentChanged() override;

	protected:

		virtual void			ComputeLocalMatrix(Matrix4& localMatrix) { localMatrix = Matrix4::Identity; }
		void					SetLocalMatrixDirty();

	private:

		/// @brief Its world matrix and its descendants' are computed again
		void					InvalidateWorldMatrix();
		/// @brief The nodes under entity (its children's, theirs for a child without a node...) compute their world matrix again
		static void				InvalidateWorldMatricesBelow(Entity& entity);

	private:

		bool					_localMatrixDirty = true;
		/// @brief Never false while an ancestor node's is true (computing it computes theirs first): an invalidation stops at a node
		/// invalidated already, its descendants are too
		bool					_worldMatrixDirty = true;
		Matrix4					_localMatrix = Matrix4::Identity;
		Matrix4					_worldMatrix = Matrix4::Identity;
	};
}
