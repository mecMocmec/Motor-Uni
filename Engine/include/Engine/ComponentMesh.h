#pragma once

#include "Engine/Component.h"
#include "Engine/Mesh.h"
#include "Engine/Uid.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace Engine
{
class ComponentMesh : public Component
{
public:
    static constexpr ComponentType kType = ComponentType::Mesh;

    ComponentMesh(GameObject& owner, std::shared_ptr<Mesh> mesh, Uid meshUid = 0, std::string primitive = {});
    ~ComponentMesh() override;

    const std::shared_ptr<Mesh>& GetMesh() const { return m_mesh; }
    Uid GetMeshUid() const { return m_meshUid; }
    const std::string& GetPrimitive() const { return m_primitive; }

    void SetMesh(std::shared_ptr<Mesh> mesh, Uid meshUid, std::string primitive = {});

    bool ShowTriangleNormals() const { return m_showTriangleNormals; }
    void SetShowTriangleNormals(bool show) { m_showTriangleNormals = show; }
    bool ShowVertexNormals() const { return m_showVertexNormals; }
    void SetShowVertexNormals(bool show) { m_showVertexNormals = show; }

    bool HasColor() const { return m_hasColor; }
    const glm::vec3& GetColor() const { return m_color; }
    void SetColor(const glm::vec3& color) { m_color = color; m_hasColor = true; }
    void ClearColor() { m_hasColor = false; }

private:
    void ReleaseResource();

    std::shared_ptr<Mesh> m_mesh;
    Uid m_meshUid = 0;
    std::string m_primitive;
    bool m_showTriangleNormals = false;
    bool m_showVertexNormals = false;
    glm::vec3 m_color{0.8f};
    bool m_hasColor = false;
};
}
