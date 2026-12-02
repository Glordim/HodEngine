#include <gtest/gtest.h>

#include <HodEngine/RendererComponents/Components/CameraComponent.hpp>

#include <HodEngine/Game/Components/Node2dComponent.hpp>
#include <HodEngine/Game/Entity.hpp>
#include <HodEngine/Game/Scene.hpp>
#include <HodEngine/Game/World.hpp>

#include <HodEngine/Core/Memory/DefaultAllocator.hpp>
#include <HodEngine/Math/Matrix4.hpp>
#include <HodEngine/Math/Vector4.hpp>

using namespace hod;

namespace
{
	constexpr float Tolerance = 0.0001f;

	void ExpectClip(const Matrix4& projection, const Matrix4& view, const Vector2& worldPosition, float x, float y)
	{
		Vector4 clip = projection * Matrix4::Inverse(view) * Vector4(worldPosition.GetX(), worldPosition.GetY(), 0.0f, 1.0f);
		EXPECT_NEAR(clip.GetX(), x, Tolerance);
		EXPECT_NEAR(clip.GetY(), y, Tolerance);
	}
}

// Without a camera in the world (a play without one): orthographic, 5 units above and below the origin, as a camera's defaults
TEST(Camera, DefaultPointOfView)
{
	Matrix4 projection;
	Matrix4 view;
	CameraComponent::GetMatrices(nullptr, 2.0f, projection, view);

	ExpectClip(projection, view, Vector2(10.0f, 5.0f), 1.0f, 1.0f);
	ExpectClip(projection, view, Vector2(-10.0f, -5.0f), -1.0f, -1.0f);
	ExpectClip(projection, view, Vector2::Zero, 0.0f, 0.0f);
}

// A camera of a world: its size, seen from its node
TEST(Camera, CameraOfAWorld)
{
	World* world = DefaultAllocator::GetInstance().New<World>(); // Not initialized: no frame job nor systems needed
	Scene* scene = DefaultAllocator::GetInstance().New<Scene>();
	world->AddScene(scene);

	CameraComponent* camera = scene->CreateEntity("Camera")->AddComponent<CameraComponent>();
	camera->SetSize(2.0f);
	camera->GetComponent<Node2dComponent>()->SetPosition(Vector2(3.0f, 4.0f));

	Matrix4 projection;
	Matrix4 view;
	CameraComponent::GetMatrices(camera, 1.0f, projection, view);
	ExpectClip(projection, view, Vector2(3.0f, 4.0f), 0.0f, 0.0f);
	ExpectClip(projection, view, Vector2(5.0f, 6.0f), 1.0f, 1.0f);

	DefaultAllocator::GetInstance().Delete(world);
}
