#pragma once

#include "Engine/Aabb.h"

#include <glm/glm.hpp>

namespace Engine
{
struct Ray
{
    glm::vec3 origin{0.0f};
    glm::vec3 direction{0.0f, 0.0f, 1.0f};
};

bool IntersectRayAabb(const Ray& ray, const Aabb& box, float& distance);
bool IntersectRayTriangle(const glm::vec3& origin, const glm::vec3& direction, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, float& distance);
}
