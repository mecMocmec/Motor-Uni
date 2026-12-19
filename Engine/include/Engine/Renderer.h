#pragma once

#include "Engine/DebugDraw.h"
#include "Engine/Frustum.h"
#include "Engine/Ray.h"
#include "Engine/Texture.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <unordered_set>

namespace Engine
{
class ComponentCamera;
class GameObject;
class Scene;

enum class CullingSource
{
    EditorCamera,
    SceneCamera
};

struct RendererSettings
{
    bool depthTest = true;
    bool cullFace = true;
    bool cullBackFaces = true;
    bool frontFaceCounterClockwise = true;
    bool wireframe = false;
    bool blend = false;
    glm::vec3 clearColor{0.12f, 0.12f, 0.14f};

    bool frustumCulling = false;
    CullingSource cullingSource = CullingSource::SceneCamera;
    bool drawAabbs = false;
    bool drawCameraFrustums = true;
    bool highlightSelection = true;
    bool useOctree = true;
    bool drawOctree = false;
    bool drawPickRay = true;
};

struct RenderStats
{
    int meshesTotal = 0;
    int meshesDrawn = 0;
    int meshesCulled = 0;
    int aabbTests = 0;
};

class Renderer
{
public:
    bool Init();
    void Shutdown();

    void ResizeTarget(int width, int height);
    void RenderScene(const Scene& scene, const ComponentCamera& camera);

    RendererSettings& GetSettings() { return m_settings; }
    const RendererSettings& GetSettings() const { return m_settings; }
    const RenderStats& GetStats() const { return m_stats; }

    void SetPickRay(const Ray& ray, float length)
    {
        m_pickRay = ray;
        m_pickLength = length;
        m_hasPickRay = true;
    }

    std::uint32_t TargetTexture() const { return m_colorTex; }
    int TargetWidth() const { return m_width; }
    int TargetHeight() const { return m_height; }

private:
    void DestroyTarget();
    void DrawGameObject(const GameObject& gameObject, const Frustum* cullingFrustum, const std::unordered_set<const GameObject*>* visibleStatic);
    void DrawMeshesFlat(const GameObject& gameObject);
    void DrawSelectionHighlight(const GameObject* selected);
    void DrawDebugLines(const Scene& scene, float aspect, const Frustum* cullingFrustum);

    std::uint32_t m_program = 0;
    std::int32_t m_locModel = -1;
    std::int32_t m_locView = -1;
    std::int32_t m_locProjection = -1;
    std::int32_t m_locSampler = -1;
    std::int32_t m_locUseTexture = -1;
    std::int32_t m_locUseFlatColor = -1;
    std::int32_t m_locFlatColor = -1;
    std::int32_t m_locUseMaterialColor = -1;
    std::int32_t m_locMaterialColor = -1;
    std::shared_ptr<Texture> m_checkers;
    RendererSettings m_settings;
    RenderStats m_stats;
    DebugDraw m_debug;
    Ray m_pickRay;
    float m_pickLength = 0.0f;
    bool m_hasPickRay = false;

    std::uint32_t m_fbo = 0;
    std::uint32_t m_colorTex = 0;
    std::uint32_t m_depthRbo = 0;
    int m_width = 0;
    int m_height = 0;
};
}
