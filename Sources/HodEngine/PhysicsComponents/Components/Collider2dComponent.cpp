#include "HodEngine/PhysicsComponents/Pch.hpp"
#include "HodEngine/PhysicsComponents/Components/Collider2dComponent.hpp"
#include "HodEngine/PhysicsComponents/Components/Rigidbody2dComponent.hpp"
#include "HodEngine/Game/Components/Node2dComponent.hpp"
#include "HodEngine/Game/Entity.hpp"

#include "HodEngine/Game/Scene.hpp"

#include <HodEngine/Physics/Physics.hpp>
#include <HodEngine/Physics/Body.hpp>
#include <HodEngine/Physics/Collider.hpp>

#include <HodEngine/Core/Output/OutputService.hpp>
#include <HodEngine/Core/Reflection/Traits/ReflectionTraitAllowedClasses.hpp>
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitHide.hpp"
#include "HodEngine/Core/Reflection/Traits/ReflectionTraitIcon.hpp"
#include <HodEngine/ImGui/Font/IconsMaterialDesignIcons.h>
#include <HodEngine/Math/Math.hpp>
#include <HodEngine/Math/Matrix4.hpp>

#include <cmath>

namespace hod::inline physics
{
	DESCRIBE_REFLECTED_CLASS(Collider2dComponent)
	{
		HOD_TRAIT(ReflectionTraitIcon, ICON_MDI_SHAPE_OUTLINE);
		// The base of the colliders, without a shape: not offered in the editor
		HOD_TRAIT(ReflectionTraitHide);

		// Not a Rigidbody2d: a collider without one is static (see TODO.txt)
		HOD_REQUIRED_COMPONENT(_node2d);

		HOD_PROPERTY(_isTrigger);
		HOD_PROPERTY(_friction);
		HOD_PROPERTY(_density);
	}

	Collider2dComponent::Collider2dComponent()
	{
		
	}

	Collider2dComponent::~Collider2dComponent()
	{
		// collider owned by rigidoby
	}

	/// @brief
	/// @param matrix
	/// @return
	ShapeTransform ShapeTransform::FromMatrix(const Matrix4& matrix)
	{
		ShapeTransform transform;
		transform._position = matrix.GetTranslation();
		transform._rotation = RadianToDegree(std::atan2(matrix[1][0], matrix[0][0]));
		float scaleX = std::sqrt(matrix[0][0] * matrix[0][0] + matrix[1][0] * matrix[1][0]);
		float scaleY = std::sqrt(matrix[0][1] * matrix[0][1] + matrix[1][1] * matrix[1][1]);
		if (matrix[0][0] * matrix[1][1] - matrix[0][1] * matrix[1][0] < 0.0f)
		{
			scaleY = -scaleY; // Mirrored
		}
		transform._scale = Vector2(scaleX, scaleY);
		return transform;
	}

	/// @brief
	/// @param point
	/// @return
	Vector2 ShapeTransform::Apply(const Vector2& point) const
	{
		float radians = DegreeToRadian(_rotation);
		float cos = std::cos(radians);
		float sin = std::sin(radians);
		float x = point.GetX() * _scale.GetX();
		float y = point.GetY() * _scale.GetY();
		return Vector2(_position.GetX() + x * cos - y * sin, _position.GetY() + x * sin + y * cos);
	}

	/// @brief
	/// @param size
	/// @param rotation
	/// @param bodySize
	/// @param bodyRotation
	void ShapeTransform::ApplyToBox(const Vector2& size, float rotation, Vector2& bodySize, float& bodyRotation) const
	{
		// Its axes turned then scaled
		float   radians = DegreeToRadian(rotation);
		float   cos = std::cos(radians);
		float   sin = std::sin(radians);
		Vector2 xAxis(cos * size.GetX() * _scale.GetX(), sin * size.GetX() * _scale.GetY());
		Vector2 yAxis(-sin * size.GetY() * _scale.GetX(), cos * size.GetY() * _scale.GetY());
		bodySize = Vector2(std::sqrt(xAxis.GetX() * xAxis.GetX() + xAxis.GetY() * xAxis.GetY()), std::sqrt(yAxis.GetX() * yAxis.GetX() + yAxis.GetY() * yAxis.GetY()));
		bodyRotation = _rotation + RadianToDegree(std::atan2(xAxis.GetY(), xAxis.GetX()));
		if (bodySize.GetX() == 0.0f)
		{
			bodyRotation = _rotation + RadianToDegree(std::atan2(yAxis.GetY(), yAxis.GetX())) - 90.0f;
		}
	}

	/// @brief 
	void Collider2dComponent::OnStart()
	{
		_rigidbody = GetComponentInParent<Rigidbody2dComponent>();
		if (_rigidbody == nullptr)
		{
			OUTPUT_ERROR("{} on '{}': no Rigidbody2d on the entity or its parents, the collider is ignored", GetReflectionDescriptorV().GetDisplayName(), GetOwner()->GetName());
		}
	}

	/// @brief
	/// @return
	Rigidbody2dComponent* Collider2dComponent::GetRigidbody()
	{
		if (_rigidbody == nullptr)
		{
			_rigidbody = GetComponentInParent<Rigidbody2dComponent>();
		}
		return _rigidbody.Get();
	}

	/// @brief 
	/// @return 
	Vector2 Collider2dComponent::GetScale() const
	{
		return _node2d->GetScale();
	}

	/// @brief
	/// @param transform
	/// @param geometry
	void Collider2dComponent::GetGeometry(const ShapeTransform& transform, ColliderGeometry& geometry) const
	{
		(void)transform;
		(void)geometry;
	}
}
