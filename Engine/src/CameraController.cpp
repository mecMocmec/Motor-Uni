#include "Engine/CameraController.h"

#include "Engine/ComponentTransform.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace Engine
{
namespace
{
constexpr float kMinDistance = 0.01f;
constexpr float kMaxDistance = 1.0e6f;
constexpr float kDollyDragFactor = 0.01f;
constexpr float kMinSpeed = 0.01f;
constexpr float kMaxSpeed = 10000.0f;
constexpr float kVelocitySmoothing = 12.0f;
constexpr float kFocusSmoothing = 10.0f;
constexpr float kMaxPitch = 89.0f * 3.14159265358979323846f / 180.0f;
}

CameraController::CameraController() : m_cameraObject("Editor Camera")
{
    m_cameraComponent = &m_cameraObject.AddComponent<ComponentCamera>();
    Frame(glm::vec3(0.0f), 1.5f, true, false);
}

glm::vec3 CameraController::Forward() const
{
    return glm::vec3(std::sin(m_yaw) * std::cos(m_pitch), std::sin(m_pitch), -std::cos(m_yaw) * std::cos(m_pitch));
}

glm::vec3 CameraController::Right() const
{
    return glm::vec3(std::cos(m_yaw), 0.0f, std::sin(m_yaw));
}

glm::vec3 CameraController::Up() const
{
    return glm::cross(Right(), Forward());
}

void CameraController::SetYawPitch(float yaw, float pitch)
{
    m_yaw = yaw;
    m_pitch = std::clamp(pitch, -kMaxPitch, kMaxPitch);
}

void CameraController::LookDirection(const glm::vec3& direction)
{
    const glm::vec3 d = glm::normalize(direction);
    SetYawPitch(std::atan2(d.x, -d.z), std::asin(std::clamp(d.y, -1.0f, 1.0f)));
}

void CameraController::SyncTransform()
{
    const glm::mat3 basis(-Right(), Up(), Forward());
    ComponentTransform& transform = m_cameraObject.GetTransform();
    transform.SetPosition(m_position);
    transform.SetRotation(glm::quat_cast(basis));
    transform.UpdateGlobal(glm::mat4(1.0f));
}

void CameraController::Frame(const glm::vec3& center, float radius, bool resetOrientation, bool animate)
{
    radius = std::max(radius, 0.001f);
    if (resetOrientation)
    {
        LookDirection(-glm::vec3(0.6f, 0.45f, 0.8f));
    }

    const float distance = std::clamp(radius / std::sin(glm::radians(m_cameraComponent->GetFovDegrees()) * 0.5f) * 1.2f, kMinDistance, kMaxDistance);
    const glm::vec3 targetPosition = center - Forward() * distance;

    m_moveSpeed = std::clamp(distance * 0.5f, 0.5f, kMaxSpeed);

    if (animate)
    {
        m_focusing = true;
        m_focusPosition = targetPosition;
        m_focusDistance = distance;
    }
    else
    {
        m_focusing = false;
        m_position = targetPosition;
        m_distance = distance;
    }
    SyncTransform();
}

void CameraController::Update(const CameraInput& input, float deltaTime)
{
    deltaTime = std::clamp(deltaTime, 0.0f, 0.1f);
    const bool hasWheel = input.wheel != 0.0f;

    if (input.flyActive || input.orbitActive || input.panActive || input.dollyActive || hasWheel)
    {
        m_focusing = false;
    }

    if (input.flyActive)
    {
        Fly(input, deltaTime);
        if (hasWheel)
        {
            m_moveSpeed = std::clamp(m_moveSpeed * std::pow(m_settings.speedWheelFactor, input.wheel), kMinSpeed, kMaxSpeed);
        }
    }
    else
    {
        m_velocity = glm::vec3(0.0f);
        if (hasWheel)
        {
            ZoomBy(std::exp(-input.wheel * m_settings.wheelZoomFactor));
        }
    }

    if (input.orbitActive)
    {
        Orbit(input);
    }
    if (input.panActive)
    {
        Pan(input);
    }
    if (input.dollyActive)
    {
        ZoomBy(std::exp(-(input.mouseDelta.x - input.mouseDelta.y) * kDollyDragFactor));
    }

    if (m_focusing)
    {
        UpdateFocusAnimation(deltaTime);
    }
    UpdateClipPlanes();
    SyncTransform();
}

void CameraController::Fly(const CameraInput& input, float deltaTime)
{
    SetYawPitch(m_yaw + input.mouseDelta.x * m_settings.lookSensitivity, m_pitch - input.mouseDelta.y * m_settings.lookSensitivity);

    glm::vec3 direction(0.0f);
    if (input.moveForward)
    {
        direction += Forward();
    }
    if (input.moveBack)
    {
        direction -= Forward();
    }
    if (input.moveRight)
    {
        direction += Right();
    }
    if (input.moveLeft)
    {
        direction -= Right();
    }
    if (input.moveUp)
    {
        direction += glm::vec3(0.0f, 1.0f, 0.0f);
    }
    if (input.moveDown)
    {
        direction -= glm::vec3(0.0f, 1.0f, 0.0f);
    }

    glm::vec3 targetVelocity(0.0f);
    if (glm::dot(direction, direction) > 0.0f)
    {
        targetVelocity = glm::normalize(direction) * m_moveSpeed * (input.fast ? 2.0f : 1.0f);
    }

    const float blend = 1.0f - std::exp(-kVelocitySmoothing * deltaTime);
    m_velocity = glm::mix(m_velocity, targetVelocity, blend);
    m_position += m_velocity * deltaTime;
}

void CameraController::Orbit(const CameraInput& input)
{
    const glm::vec3 pivot = Pivot();
    SetYawPitch(m_yaw + input.mouseDelta.x * m_settings.lookSensitivity, m_pitch - input.mouseDelta.y * m_settings.lookSensitivity);
    m_position = pivot - Forward() * m_distance;
}

void CameraController::Pan(const CameraInput& input)
{
    const float worldPerPixel =
        2.0f * m_distance * std::tan(glm::radians(m_cameraComponent->GetFovDegrees()) * 0.5f) / std::max(input.viewportHeight, 1.0f);
    m_position += (-Right() * input.mouseDelta.x + Up() * input.mouseDelta.y) * worldPerPixel;
}

void CameraController::ZoomBy(float factor)
{
    const glm::vec3 pivot = Pivot();
    m_distance = std::clamp(m_distance * factor, kMinDistance, kMaxDistance);
    m_position = pivot - Forward() * m_distance;
}

void CameraController::UpdateFocusAnimation(float deltaTime)
{
    const float blend = 1.0f - std::exp(-kFocusSmoothing * deltaTime);
    m_position = glm::mix(m_position, m_focusPosition, blend);
    m_distance = glm::mix(m_distance, m_focusDistance, blend);

    const float tolerance = 1.0e-3f * m_focusDistance;
    if (glm::distance(m_position, m_focusPosition) < tolerance && std::abs(m_distance - m_focusDistance) < tolerance)
    {
        m_position = m_focusPosition;
        m_distance = m_focusDistance;
        m_focusing = false;
    }
}

void CameraController::UpdateClipPlanes()
{
    m_cameraComponent->SetClipPlanes(std::max(0.01f, m_distance * 0.002f), std::max(1000.0f, m_distance * 200.0f));
}
}
