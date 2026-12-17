#include "Engine/Frustum.h"

namespace Engine
{
Frustum Frustum::FromViewProjection(const glm::mat4& viewProjection)
{
    Frustum frustum;

    const glm::vec4 row0(viewProjection[0][0], viewProjection[1][0], viewProjection[2][0], viewProjection[3][0]);
    const glm::vec4 row1(viewProjection[0][1], viewProjection[1][1], viewProjection[2][1], viewProjection[3][1]);
    const glm::vec4 row2(viewProjection[0][2], viewProjection[1][2], viewProjection[2][2], viewProjection[3][2]);
    const glm::vec4 row3(viewProjection[0][3], viewProjection[1][3], viewProjection[2][3], viewProjection[3][3]);

    frustum.m_planes = {row3 + row0, row3 - row0, row3 + row1, row3 - row1, row3 + row2, row3 - row2};
    for (glm::vec4& plane : frustum.m_planes)
    {
        plane /= glm::length(glm::vec3(plane));
    }

    const glm::mat4 inverse = glm::inverse(viewProjection);
    const glm::vec2 ndc[4] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
    for (std::size_t i = 0; i < 4; ++i)
    {
        const glm::vec4 nearPoint = inverse * glm::vec4(ndc[i], -1.0f, 1.0f);
        const glm::vec4 farPoint = inverse * glm::vec4(ndc[i], 1.0f, 1.0f);
        frustum.m_corners[i] = glm::vec3(nearPoint) / nearPoint.w;
        frustum.m_corners[i + 4] = glm::vec3(farPoint) / farPoint.w;
    }
    return frustum;
}

FrustumResult Frustum::Test(const Aabb& box) const
{
    const std::array<glm::vec3, 8> corners = box.Corners();

    int planesFullyInside = 0;
    for (const glm::vec4& plane : m_planes)
    {
        int cornersInside = 0;
        for (const glm::vec3& corner : corners)
        {
            if (glm::dot(glm::vec3(plane), corner) + plane.w >= 0.0f)
            {
                ++cornersInside;
            }
        }
        if (cornersInside == 0)
        {
            return FrustumResult::Outside;
        }
        if (cornersInside == 8)
        {
            ++planesFullyInside;
        }
    }
    return planesFullyInside == 6 ? FrustumResult::Inside : FrustumResult::Intersecting;
}
}
