#pragma once

#include "Engine/GameObject.h"
#include "Engine/Octree.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Engine
{
struct SceneStats
{
    int gameObjects = 0;
    int meshComponents = 0;
    std::uint64_t vertices = 0;
    std::uint64_t triangles = 0;
};

class Scene
{
public:
    Scene();

    GameObject& GetRoot() const { return *m_root; }

    GameObject& CreateGameObject(std::string name, GameObject* parent = nullptr);
    void Destroy(GameObject& gameObject);
    bool Reparent(GameObject& gameObject, GameObject& newParent);
    void Clear();

    void Update();
    SceneStats ComputeStats() const;

    GameObject* GetSelected() const { return m_selected; }
    void Select(GameObject* gameObject) { m_selected = gameObject; }

    const Octree& GetOctree() const { return m_octree; }
    void MarkOctreeDirty() { m_octreeDirty = true; }

private:
    void RebuildOctree();

    std::unique_ptr<GameObject> m_root;
    GameObject* m_selected = nullptr;
    Octree m_octree;
    bool m_octreeDirty = true;
};
}
