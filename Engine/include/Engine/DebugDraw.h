#pragma once

#include "Engine/Aabb.h"
#include "Engine/Frustum.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace Engine
{
class DebugDraw
{
public:
    void Init();
    void Shutdown();

    void Clear() { m_vertices.clear(); }
    bool IsEmpty() const { return m_vertices.empty(); }

    void AddLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
    void AddBox(const Aabb& box, const glm::vec3& color);
    void AddFrustum(const Frustum& frustum, const glm::vec3& color);

    void Draw();

private:
    struct LineVertex
    {
        glm::vec3 position;
        glm::vec3 color;
    };

    std::vector<LineVertex> m_vertices;
    std::uint32_t m_vao = 0;
    std::uint32_t m_vbo = 0;
};
}
