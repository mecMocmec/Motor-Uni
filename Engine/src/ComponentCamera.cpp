#include "Engine/ComponentCamera.h"

#include "Engine/ComponentTransform.h"
#include "Engine/GameObject.h"

#include <glm/gtc/matrix_transform.hpp>

namespace Engine
{
ComponentCamera::ComponentCamera(GameObject& owner) : Component(kType, owner) {}

void ComponentCamera::SetClipPlanes(float nearPlane, float farPlane)
{
    m_nearPlane = nearPlane;
    m_farPlane = farPlane;
}

glm::vec3 ComponentCamera::GetPosition() const
{
    return glm::vec3(GetOwner().GetTransform().GetGlobalMatrix()[3]);
}

glm::vec3 ComponentCamera::GetForward() const
{
    return glm::normalize(glm::vec3(GetOwner().GetTransform().GetGlobalMatrix() * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)));
}

glm::vec3 ComponentCamera::GetUp() const
{
    return glm::normalize(glm::vec3(GetOwner().GetTransform().GetGlobalMatrix() * glm::vec4(0.0f, 1.0f, 0.0f, 0.0f)));
}

glm::mat4 ComponentCamera::GetViewMatrix() const
{
    const glm::vec3 position = GetPosition();
    return glm::lookAt(position, position + GetForward(), GetUp());
}

glm::mat4 ComponentCamera::GetProjectionMatrix(float aspectRatio) const
{
    return glm::perspective(glm::radians(m_fovDegrees), aspectRatio, m_nearPlane, m_farPlane);
}

Frustum ComponentCamera::GetFrustum(float aspectRatio) const
{
    return Frustum::FromViewProjection(GetProjectionMatrix(aspectRatio) * GetViewMatrix());
}
}
