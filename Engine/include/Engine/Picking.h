#pragma once

#include "Engine/Ray.h"

namespace Engine
{
class GameObject;
class Scene;

struct PickResult
{
    GameObject* gameObject = nullptr;
    float distance = 0.0f;
    int aabbTests = 0;
    int triangleTests = 0;
};

PickResult PickGameObject(const Scene& scene, const Ray& ray, bool useOctree);
}
