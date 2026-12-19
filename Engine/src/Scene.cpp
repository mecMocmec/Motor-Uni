#include "Engine/Scene.h"

#include "Engine/ComponentMesh.h"
#include "Engine/ComponentTransform.h"
#include "Engine/Log.h"

namespace Engine
{
namespace
{
void AccumulateStats(const GameObject& gameObject, SceneStats& stats)
{
    ++stats.gameObjects;
    if (const ComponentMesh* meshComponent = gameObject.GetComponent<ComponentMesh>())
    {
        if (meshComponent->GetMesh() != nullptr)
        {
            ++stats.meshComponents;
            stats.vertices += meshComponent->GetMesh()->GetVertices().size();
            stats.triangles += meshComponent->GetMesh()->GetTriangleCount();
        }
    }
    for (const auto& child : gameObject.GetChildren())
    {
        AccumulateStats(*child, stats);
    }
}

void CollectStatic(GameObject& gameObject, std::vector<GameObject*>& out)
{
    if (gameObject.IsStatic() && gameObject.HasAabb() && gameObject.IsActiveInHierarchy())
    {
        out.push_back(&gameObject);
    }
    for (const auto& child : gameObject.GetChildren())
    {
        CollectStatic(*child, out);
    }
}
}

Scene::Scene() : m_root(std::make_unique<GameObject>("Root")) {}

GameObject& Scene::CreateGameObject(std::string name, GameObject* parent)
{
    GameObject& owner = (parent != nullptr) ? *parent : *m_root;
    GameObject& created = owner.CreateChild(std::move(name));
    ENGINE_LOGF("GameObject '{}' created", created.GetName());
    return created;
}

void Scene::Destroy(GameObject& gameObject)
{
    if (&gameObject == m_root.get() || gameObject.GetParent() == nullptr)
    {
        return;
    }
    if (m_selected == &gameObject || (m_selected != nullptr && m_selected->IsDescendantOf(&gameObject)))
    {
        m_selected = nullptr;
    }
    ENGINE_LOGF("GameObject '{}' destroyed", gameObject.GetName());
    gameObject.GetParent()->RemoveChild(&gameObject);
    m_octreeDirty = true;
}

bool Scene::Reparent(GameObject& gameObject, GameObject& newParent)
{
    if (&gameObject == m_root.get() || &gameObject == &newParent || newParent.IsDescendantOf(&gameObject) || gameObject.GetParent() == &newParent)
    {
        return false;
    }

    const glm::mat4 world = gameObject.GetTransform().GetGlobalMatrix();
    const glm::mat4 local = glm::inverse(newParent.GetTransform().GetGlobalMatrix()) * world;

    std::unique_ptr<GameObject> detached = gameObject.GetParent()->DetachChild(&gameObject);
    newParent.AdoptChild(std::move(detached));
    gameObject.GetTransform().SetFromMatrix(local);

    m_octreeDirty = true;
    ENGINE_LOGF("GameObject '{}' moved under '{}'", gameObject.GetName(), newParent.GetName());
    return true;
}

void Scene::Clear()
{
    m_selected = nullptr;
    m_octree.Clear();
    m_octreeDirty = true;
    m_root = std::make_unique<GameObject>("Root");
}

void Scene::Update()
{
    m_root->UpdateTransforms(glm::mat4(1.0f));
    if (m_octreeDirty)
    {
        RebuildOctree();
    }
}

void Scene::RebuildOctree()
{
    std::vector<GameObject*> staticObjects;
    CollectStatic(*m_root, staticObjects);
    m_octree.Build(staticObjects);
    m_octreeDirty = false;
}

SceneStats Scene::ComputeStats() const
{
    SceneStats stats;
    for (const auto& child : m_root->GetChildren())
    {
        AccumulateStats(*child, stats);
    }
    return stats;
}
}
