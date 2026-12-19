#pragma once

#include "Engine/Component.h"
#include "Engine/Frustum.h"
#include "Engine/Ray.h"

#include <glm/glm.hpp>

namespace Engine
{
class ComponentCamera : public Component
{
public:
    static constexpr ComponentType kType = ComponentType::Camera;

    explicit ComponentCamera(GameObject& owner);

    float GetFovDegrees() const { return m_fovDegrees; }
    void SetFovDegrees(float fovDegrees) { m_fovDegrees = fovDegrees; }
    float GetNearPlane() const { return m_nearPlane; }
    float GetFarPlane() const { return m_farPlane; }
    void SetClipPlanes(float nearPlane, float farPlane);

    glm::vec3 GetPosition() const;
    glm::vec3 GetForward() const;
    glm::vec3 GetUp() const;

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix(float aspectRatio) const;
    Frustum GetFrustum(float aspectRatio) const;
    Ray ScreenRay(float ndcX, float ndcY, float aspectRatio) const;

private:
    float m_fovDegrees = 60.0f;
    float m_nearPlane = 0.1f;
    float m_farPlane = 1000.0f;
};
}
