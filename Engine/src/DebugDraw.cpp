#include "Engine/DebugDraw.h"

#include "GLInclude.h"

#include <cstddef>

namespace Engine
{
void DebugDraw::Init()
{
    glGenVertexArrays(1, &m_vao);
    glBindVertexArray(m_vao);

    glGenBuffers(1, &m_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(offsetof(LineVertex, position)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(offsetof(LineVertex, color)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

void DebugDraw::Shutdown()
{
    glDeleteBuffers(1, &m_vbo);
    glDeleteVertexArrays(1, &m_vao);
    m_vbo = 0;
    m_vao = 0;
}

void DebugDraw::AddLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color)
{
    m_vertices.push_back(LineVertex{from, color});
    m_vertices.push_back(LineVertex{to, color});
}

void DebugDraw::AddBox(const Aabb& box, const glm::vec3& color)
{
    static const int edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    const std::array<glm::vec3, 8> corners = box.Corners();
    for (const auto& edge : edges)
    {
        AddLine(corners[static_cast<std::size_t>(edge[0])], corners[static_cast<std::size_t>(edge[1])], color);
    }
}

void DebugDraw::AddFrustum(const Frustum& frustum, const glm::vec3& color)
{
    const std::array<glm::vec3, 8>& corners = frustum.GetCorners();
    for (std::size_t i = 0; i < 4; ++i)
    {
        const std::size_t next = (i + 1) % 4;
        AddLine(corners[i], corners[next], color);
        AddLine(corners[i + 4], corners[next + 4], color);
        AddLine(corners[i], corners[i + 4], color);
    }
}

void DebugDraw::Draw()
{
    if (m_vertices.empty())
    {
        return;
    }
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_vertices.size() * sizeof(LineVertex)), m_vertices.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(m_vertices.size()));
    glBindVertexArray(0);
}
}
