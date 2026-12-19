#include "Engine/Ray.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Engine
{
bool IntersectRayAabb(const Ray& ray, const Aabb& box, float& distance)
{
    float tMin = 0.0f;
    float tMax = std::numeric_limits<float>::max();
    for (int axis = 0; axis < 3; ++axis)
    {
        const float origin = ray.origin[axis];
        const float direction = ray.direction[axis];
        if (std::fabs(direction) < 1.0e-8f)
        {
            if (origin < box.min[axis] || origin > box.max[axis])
            {
                return false;
            }
            continue;
        }
        float t1 = (box.min[axis] - origin) / direction;
        float t2 = (box.max[axis] - origin) / direction;
        if (t1 > t2)
        {
            std::swap(t1, t2);
        }
        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);
        if (tMin > tMax)
        {
            return false;
        }
    }
    distance = tMin;
    return true;
}

bool IntersectRayTriangle(const glm::vec3& origin, const glm::vec3& direction, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, float& distance)
{
    const glm::vec3 edge1 = b - a;
    const glm::vec3 edge2 = c - a;
    const glm::vec3 p = glm::cross(direction, edge2);
    const float determinant = glm::dot(edge1, p);
    if (std::fabs(determinant) < 1.0e-12f)
    {
        return false;
    }
    const float inverse = 1.0f / determinant;
    const glm::vec3 toOrigin = origin - a;
    const float u = glm::dot(toOrigin, p) * inverse;
    if (u < 0.0f || u > 1.0f)
    {
        return false;
    }
    const glm::vec3 q = glm::cross(toOrigin, edge1);
    const float v = glm::dot(direction, q) * inverse;
    if (v < 0.0f || u + v > 1.0f)
    {
        return false;
    }
    const float t = glm::dot(edge2, q) * inverse;
    if (t <= 0.0f)
    {
        return false;
    }
    distance = t;
    return true;
}
}
