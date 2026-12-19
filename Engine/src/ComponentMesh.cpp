#include "Engine/ComponentMesh.h"

#include "Engine/ResourceManager.h"

#include <utility>

namespace Engine
{
ComponentMesh::ComponentMesh(GameObject& owner, std::shared_ptr<Mesh> mesh, Uid meshUid, std::string primitive)
    : Component(kType, owner), m_mesh(std::move(mesh)), m_meshUid(meshUid), m_primitive(std::move(primitive))
{
}

ComponentMesh::~ComponentMesh()
{
    ReleaseResource();
}

void ComponentMesh::ReleaseResource()
{
    if (m_meshUid != 0)
    {
        if (ResourceManager* manager = ResourceManager::Instance())
        {
            manager->Release(m_meshUid);
        }
        m_meshUid = 0;
    }
}

void ComponentMesh::SetMesh(std::shared_ptr<Mesh> mesh, Uid meshUid, std::string primitive)
{
    ReleaseResource();
    m_mesh = std::move(mesh);
    m_meshUid = meshUid;
    m_primitive = std::move(primitive);
}
}
