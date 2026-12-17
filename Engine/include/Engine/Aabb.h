#pragma once

#include <glm/glm.hpp>

#include <array>
#include <limits>

namespace Engine
{
struct Aabb
{
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};

    glm::vec3 Center() const { return (min + max) * 0.5f; }

    std::array<glm::vec3, 8> Corners() const
    {
        std::array<glm::vec3, 8> corners;
        for (int i = 0; i < 8; ++i)
        {
            corners[static_cast<std::size_t>(i)] = glm::vec3((i & 1) ? max.x : min.x, (i & 2) ? max.y : min.y, (i & 4) ? max.z : min.z);
        }
        return corners;
    }

    Aabb Transformed(const glm::mat4& matrix) const
    {
        Aabb result{glm::vec3(std::numeric_limits<float>::max()), glm::vec3(std::numeric_limits<float>::lowest())};
        for (const glm::vec3& corner : Corners())
        {
            const glm::vec3 world = glm::vec3(matrix * glm::vec4(corner, 1.0f));
            result.min = glm::min(result.min, world);
            result.max = glm::max(result.max, world);
        }
        return result;
    }
};
}
