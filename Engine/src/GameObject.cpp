#include "Engine/GameObject.h"

#include "Engine/ComponentMesh.h"
#include "Engine/ComponentTransform.h"

#include <algorithm>
#include <limits>

namespace Engine
{
namespace
{
void AccumulateAabb(const GameObject& gameObject, glm::vec3& outMin, glm::vec3& outMax, bool& found)
{
    if (gameObject.HasAabb())
    {
        outMin = glm::min(outMin, gameObject.GetWorldAabb().min);
        outMax = glm::max(outMax, gameObject.GetWorldAabb().max);
        found = true;
    }
    for (const auto& child : gameObject.GetChildren())
    {
        AccumulateAabb(*child, outMin, outMax, found);
    }
}
}

GameObject::GameObject(std::string name, GameObject* parent) : m_name(std::move(name)), m_parent(parent)
{
    m_transform = &AddComponent<ComponentTransform>();
}

GameObject::~GameObject() = default;

GameObject& GameObject::CreateChild(std::string name)
{
    m_children.push_back(std::make_unique<GameObject>(std::move(name), this));
    return *m_children.back();
}

void GameObject::RemoveChild(const GameObject* child)
{
    std::erase_if(m_children, [child](const std::unique_ptr<GameObject>& candidate) { return candidate.get() == child; });
}

bool GameObject::IsDescendantOf(const GameObject* ancestor) const
{
    for (const GameObject* current = m_parent; current != nullptr; current = current->m_parent)
    {
        if (current == ancestor)
        {
            return true;
        }
    }
    return false;
}

bool GameObject::ComputeWorldAabb(glm::vec3& outMin, glm::vec3& outMax) const
{
    outMin = glm::vec3(std::numeric_limits<float>::max());
    outMax = glm::vec3(std::numeric_limits<float>::lowest());
    bool found = false;
    AccumulateAabb(*this, outMin, outMax, found);
    return found;
}

void GameObject::UpdateAabb()
{
    const ComponentMesh* meshComponent = GetComponent<ComponentMesh>();
    if (meshComponent == nullptr || meshComponent->GetMesh() == nullptr)
    {
        m_hasAabb = false;
        return;
    }
    const Mesh& mesh = *meshComponent->GetMesh();
    m_worldAabb = Aabb{mesh.GetAabbMin(), mesh.GetAabbMax()}.Transformed(m_transform->GetGlobalMatrix());
    m_hasAabb = true;
}

void GameObject::UpdateTransforms(const glm::mat4& parentGlobal)
{
    m_transform->UpdateGlobal(parentGlobal);
    UpdateAabb();
    for (const auto& child : m_children)
    {
        child->UpdateTransforms(m_transform->GetGlobalMatrix());
    }
}
}
