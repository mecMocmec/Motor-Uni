#pragma once

#include "Engine/Aabb.h"

#include <glm/glm.hpp>

#include <array>

namespace Engine
{
enum class FrustumResult
{
    Outside,
    Intersecting,
    Inside
};

class Frustum
{
public:
    static Frustum FromViewProjection(const glm::mat4& viewProjection);

    FrustumResult Test(const Aabb& box) const;
    const std::array<glm::vec3, 8>& GetCorners() const { return m_corners; }

private:
    std::array<glm::vec4, 6> m_planes{};
    std::array<glm::vec3, 8> m_corners{};
};
}
