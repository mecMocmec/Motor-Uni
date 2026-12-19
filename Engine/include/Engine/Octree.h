#pragma once

#include "Engine/Aabb.h"
#include "Engine/Frustum.h"
#include "Engine/Ray.h"

#include <array>
#include <memory>
#include <vector>

namespace Engine
{
class GameObject;

class Octree
{
public:
    Octree();
    ~Octree();

    void Build(const std::vector<GameObject*>& objects);
    void Clear();

    bool IsEmpty() const { return m_root == nullptr; }
    int GetObjectCount() const { return m_objectCount; }

    void Intersect(const Frustum& frustum, std::vector<GameObject*>& out, int& tests) const;
    void Intersect(const Ray& ray, std::vector<GameObject*>& out, int& tests) const;
    void CollectBoxes(std::vector<Aabb>& out) const;

private:
    struct Node
    {
        Aabb bounds;
        std::vector<GameObject*> objects;
        std::array<std::unique_ptr<Node>, 8> children;
        bool leaf = true;
    };

    static constexpr std::size_t kBucketSize = 4;
    static constexpr int kMaxDepth = 6;

    static bool Contains(const Aabb& outer, const Aabb& inner);
    static void Insert(Node& node, GameObject* gameObject, int depth);
    static void Subdivide(Node& node, int depth);
    static void QueryFrustum(const Node& node, const Frustum& frustum, std::vector<GameObject*>& out, int& tests);
    static void QueryRay(const Node& node, const Ray& ray, std::vector<GameObject*>& out, int& tests);
    static void Collect(const Node& node, std::vector<Aabb>& out);

    std::unique_ptr<Node> m_root;
    int m_objectCount = 0;
};
}
