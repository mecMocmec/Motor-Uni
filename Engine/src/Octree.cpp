#include "Engine/Octree.h"

#include "Engine/GameObject.h"

#include <algorithm>
#include <limits>

namespace Engine
{
Octree::Octree() = default;
Octree::~Octree() = default;

void Octree::Clear()
{
    m_root.reset();
    m_objectCount = 0;
}

bool Octree::Contains(const Aabb& outer, const Aabb& inner)
{
    return outer.min.x <= inner.min.x && outer.min.y <= inner.min.y && outer.min.z <= inner.min.z && outer.max.x >= inner.max.x &&
           outer.max.y >= inner.max.y && outer.max.z >= inner.max.z;
}

void Octree::Build(const std::vector<GameObject*>& objects)
{
    Clear();
    if (objects.empty())
    {
        return;
    }

    Aabb bounds{glm::vec3(std::numeric_limits<float>::max()), glm::vec3(std::numeric_limits<float>::lowest())};
    for (const GameObject* gameObject : objects)
    {
        bounds.min = glm::min(bounds.min, gameObject->GetWorldAabb().min);
        bounds.max = glm::max(bounds.max, gameObject->GetWorldAabb().max);
    }
    const glm::vec3 margin = glm::max((bounds.max - bounds.min) * 0.01f, glm::vec3(0.001f));
    bounds.min -= margin;
    bounds.max += margin;

    m_root = std::make_unique<Node>();
    m_root->bounds = bounds;
    for (GameObject* gameObject : objects)
    {
        Insert(*m_root, gameObject, 0);
    }
    m_objectCount = static_cast<int>(objects.size());
}

void Octree::Insert(Node& node, GameObject* gameObject, int depth)
{
    if (!node.leaf)
    {
        for (const auto& child : node.children)
        {
            if (Contains(child->bounds, gameObject->GetWorldAabb()))
            {
                Insert(*child, gameObject, depth + 1);
                return;
            }
        }
        node.objects.push_back(gameObject);
        return;
    }

    node.objects.push_back(gameObject);
    if (node.objects.size() > kBucketSize && depth < kMaxDepth)
    {
        Subdivide(node, depth);
    }
}

void Octree::Subdivide(Node& node, int depth)
{
    const glm::vec3 center = node.bounds.Center();
    for (int i = 0; i < 8; ++i)
    {
        auto child = std::make_unique<Node>();
        child->bounds.min = glm::vec3((i & 1) ? center.x : node.bounds.min.x, (i & 2) ? center.y : node.bounds.min.y, (i & 4) ? center.z : node.bounds.min.z);
        child->bounds.max = glm::vec3((i & 1) ? node.bounds.max.x : center.x, (i & 2) ? node.bounds.max.y : center.y, (i & 4) ? node.bounds.max.z : center.z);
        node.children[static_cast<std::size_t>(i)] = std::move(child);
    }
    node.leaf = false;

    std::vector<GameObject*> pending = std::move(node.objects);
    node.objects.clear();
    for (GameObject* gameObject : pending)
    {
        Insert(node, gameObject, depth);
    }
}

void Octree::QueryFrustum(const Node& node, const Frustum& frustum, std::vector<GameObject*>& out, int& tests)
{
    ++tests;
    if (frustum.Test(node.bounds) == FrustumResult::Outside)
    {
        return;
    }
    out.insert(out.end(), node.objects.begin(), node.objects.end());
    for (const auto& child : node.children)
    {
        if (child != nullptr)
        {
            QueryFrustum(*child, frustum, out, tests);
        }
    }
}

void Octree::QueryRay(const Node& node, const Ray& ray, std::vector<GameObject*>& out, int& tests)
{
    ++tests;
    float distance = 0.0f;
    if (!IntersectRayAabb(ray, node.bounds, distance))
    {
        return;
    }
    out.insert(out.end(), node.objects.begin(), node.objects.end());
    for (const auto& child : node.children)
    {
        if (child != nullptr)
        {
            QueryRay(*child, ray, out, tests);
        }
    }
}

void Octree::Collect(const Node& node, std::vector<Aabb>& out)
{
    if (!node.objects.empty() || !node.leaf)
    {
        out.push_back(node.bounds);
    }
    for (const auto& child : node.children)
    {
        if (child != nullptr)
        {
            Collect(*child, out);
        }
    }
}

void Octree::Intersect(const Frustum& frustum, std::vector<GameObject*>& out, int& tests) const
{
    if (m_root != nullptr)
    {
        QueryFrustum(*m_root, frustum, out, tests);
    }
}

void Octree::Intersect(const Ray& ray, std::vector<GameObject*>& out, int& tests) const
{
    if (m_root != nullptr)
    {
        QueryRay(*m_root, ray, out, tests);
    }
}

void Octree::CollectBoxes(std::vector<Aabb>& out) const
{
    if (m_root != nullptr)
    {
        Collect(*m_root, out);
    }
}
}
