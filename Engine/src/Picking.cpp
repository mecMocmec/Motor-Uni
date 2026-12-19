#include "Engine/Picking.h"

#include "Engine/ComponentMesh.h"
#include "Engine/ComponentTransform.h"
#include "Engine/GameObject.h"
#include "Engine/Scene.h"

#include <algorithm>
#include <limits>
#include <vector>

namespace Engine
{
namespace
{
struct Hit
{
    GameObject* gameObject;
    float distance;
};

void CollectCandidates(GameObject& gameObject, bool skipStatic, std::vector<GameObject*>& out)
{
    if (!gameObject.IsActive())
    {
        return;
    }
    if (gameObject.HasAabb() && !(skipStatic && gameObject.IsStatic()))
    {
        out.push_back(&gameObject);
    }
    for (const auto& child : gameObject.GetChildren())
    {
        CollectCandidates(*child, skipStatic, out);
    }
}

bool RaycastMesh(const GameObject& gameObject, const Ray& ray, float& closest, int& triangleTests)
{
    const ComponentMesh* meshComponent = gameObject.GetComponent<ComponentMesh>();
    if (meshComponent == nullptr || !meshComponent->IsActive() || meshComponent->GetMesh() == nullptr)
    {
        return false;
    }

    const glm::mat4 inverse = glm::inverse(gameObject.GetTransform().GetGlobalMatrix());
    const glm::vec3 origin = glm::vec3(inverse * glm::vec4(ray.origin, 1.0f));
    const glm::vec3 direction = glm::vec3(inverse * glm::vec4(ray.direction, 0.0f));

    const std::vector<Vertex>& vertices = meshComponent->GetMesh()->GetVertices();
    const std::vector<std::uint32_t>& indices = meshComponent->GetMesh()->GetIndices();

    bool hit = false;
    float best = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        ++triangleTests;
        float distance = 0.0f;
        if (IntersectRayTriangle(origin, direction, vertices[indices[i]].position, vertices[indices[i + 1]].position, vertices[indices[i + 2]].position,
                                 distance) &&
            distance < best)
        {
            best = distance;
            hit = true;
        }
    }
    if (hit)
    {
        closest = best;
    }
    return hit;
}
}

PickResult PickGameObject(const Scene& scene, const Ray& ray, bool useOctree)
{
    PickResult result;
    const bool octreeAvailable = useOctree && !scene.GetOctree().IsEmpty();

    std::vector<GameObject*> candidates;
    if (octreeAvailable)
    {
        scene.GetOctree().Intersect(ray, candidates, result.aabbTests);
    }
    CollectCandidates(scene.GetRoot(), octreeAvailable, candidates);

    std::vector<Hit> hits;
    for (GameObject* candidate : candidates)
    {
        if (!candidate->IsActiveInHierarchy())
        {
            continue;
        }
        ++result.aabbTests;
        float distance = 0.0f;
        if (IntersectRayAabb(ray, candidate->GetWorldAabb(), distance))
        {
            hits.push_back(Hit{candidate, distance});
        }
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.distance < b.distance; });

    float bestDistance = std::numeric_limits<float>::max();
    for (const Hit& hit : hits)
    {
        if (result.gameObject != nullptr && hit.distance > bestDistance)
        {
            break;
        }
        float distance = 0.0f;
        if (RaycastMesh(*hit.gameObject, ray, distance, result.triangleTests) && distance < bestDistance)
        {
            bestDistance = distance;
            result.gameObject = hit.gameObject;
            result.distance = distance;
        }
    }
    return result;
}
}
