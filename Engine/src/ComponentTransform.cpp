#include "Engine/ComponentTransform.h"

#include <glm/gtc/matrix_transform.hpp>

namespace Engine
{
ComponentTransform::ComponentTransform(GameObject& owner) : Component(kType, owner) {}

void ComponentTransform::SetRotation(const glm::quat& rotation)
{
    m_rotation = glm::normalize(rotation);
    m_eulerDegrees = glm::degrees(glm::eulerAngles(m_rotation));
}

void ComponentTransform::SetEulerDegrees(const glm::vec3& eulerDegrees)
{
    m_eulerDegrees = eulerDegrees;
    m_rotation = glm::quat(glm::radians(eulerDegrees));
}

void ComponentTransform::SetFromMatrix(const glm::mat4& matrix)
{
    m_position = glm::vec3(matrix[3]);

    glm::vec3 column0(matrix[0]);
    glm::vec3 column1(matrix[1]);
    glm::vec3 column2(matrix[2]);
    glm::vec3 scale(glm::length(column0), glm::length(column1), glm::length(column2));
    scale = glm::max(scale, glm::vec3(1.0e-6f));
    m_scale = scale;

    SetRotation(glm::quat_cast(glm::mat3(column0 / scale.x, column1 / scale.y, column2 / scale.z)));
}

glm::mat4 ComponentTransform::GetLocalMatrix() const
{
    return glm::translate(glm::mat4(1.0f), m_position) * glm::mat4_cast(m_rotation) * glm::scale(glm::mat4(1.0f), m_scale);
}

void ComponentTransform::UpdateGlobal(const glm::mat4& parentGlobal)
{
    m_global = parentGlobal * GetLocalMatrix();
}
}
