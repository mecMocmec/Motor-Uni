#include "Engine/Renderer.h"

#include "Engine/ComponentCamera.h"
#include "Engine/ComponentMesh.h"
#include "Engine/ComponentTexture.h"
#include "Engine/ComponentTransform.h"
#include "Engine/GameObject.h"
#include "Engine/Log.h"
#include "Engine/Scene.h"
#include "GLInclude.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Engine
{
namespace
{
constexpr const char* kVertexShader = R"(#version 460 core
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec2 texCoord;

out vec3 vNormal;
out vec2 vTexCoord;

uniform mat4 model_matrix;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    gl_Position = projection * view * model_matrix * vec4(position, 1.0);
    vNormal = mat3(transpose(inverse(model_matrix))) * normal;
    vTexCoord = texCoord;
}
)";

constexpr const char* kFragmentShader = R"(#version 460 core
in vec3 vNormal;
in vec2 vTexCoord;
out vec4 color;

uniform sampler2D ourTexture;
uniform int use_texture;
uniform int use_flat_color;
uniform vec3 flat_color;
uniform int use_material_color;
uniform vec3 material_color;

void main()
{
    if (use_flat_color == 1)
    {
        color = vec4(flat_color, 1.0);
    }
    else if (use_flat_color == 2)
    {
        color = vec4(vNormal, 1.0);
    }
    else if (use_texture == 1)
    {
        color = texture(ourTexture, vTexCoord);
    }
    else if (use_material_color == 1)
    {
        float light = 0.55 + 0.45 * max(dot(normalize(vNormal), normalize(vec3(0.4, 0.8, 0.5))), 0.0);
        color = vec4(material_color * light, 1.0);
    }
    else
    {
        color = vec4(normalize(vNormal) * 0.5 + 0.5, 1.0);
    }
}
)";

const glm::vec3 kColorVisible(0.2f, 0.9f, 0.3f);
const glm::vec3 kColorCulled(0.95f, 0.2f, 0.2f);
const glm::vec3 kColorCameraFrustum(1.0f, 1.0f, 1.0f);
const glm::vec3 kColorSelectionBox(1.0f, 0.9f, 0.1f);
const glm::vec3 kColorOctree(0.3f, 0.5f, 1.0f);
const glm::vec3 kColorPickRay(1.0f, 0.2f, 1.0f);

GLuint CompileShader(GLenum type, const char* source)
{
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == 0)
    {
        GLchar infoLog[1024];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        ENGINE_LOGF("Shader compilation error: {}", infoLog);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

const ComponentCamera* FindSceneCamera(const GameObject& gameObject)
{
    if (!gameObject.IsActive())
    {
        return nullptr;
    }
    const ComponentCamera* camera = gameObject.GetComponent<ComponentCamera>();
    if (camera != nullptr && camera->IsActive())
    {
        return camera;
    }
    for (const auto& child : gameObject.GetChildren())
    {
        if (const ComponentCamera* found = FindSceneCamera(*child))
        {
            return found;
        }
    }
    return nullptr;
}

void CollectCameraFrustums(const GameObject& gameObject, float aspect, DebugDraw& debug)
{
    if (!gameObject.IsActive())
    {
        return;
    }
    const ComponentCamera* camera = gameObject.GetComponent<ComponentCamera>();
    if (camera != nullptr && camera->IsActive())
    {
        debug.AddFrustum(camera->GetFrustum(aspect), kColorCameraFrustum);
    }
    for (const auto& child : gameObject.GetChildren())
    {
        CollectCameraFrustums(*child, aspect, debug);
    }
}

void CollectAabbs(const GameObject& gameObject, const Frustum* cullingFrustum, DebugDraw& debug)
{
    if (!gameObject.IsActive())
    {
        return;
    }
    if (gameObject.HasAabb())
    {
        const bool culled = cullingFrustum != nullptr && cullingFrustum->Test(gameObject.GetWorldAabb()) == FrustumResult::Outside;
        debug.AddBox(gameObject.GetWorldAabb(), culled ? kColorCulled : kColorVisible);
    }
    for (const auto& child : gameObject.GetChildren())
    {
        CollectAabbs(*child, cullingFrustum, debug);
    }
}
}

bool Renderer::Init()
{
    const GLuint vs = CompileShader(GL_VERTEX_SHADER, kVertexShader);
    const GLuint fs = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (vs == 0 || fs == 0)
    {
        return false;
    }

    m_program = glCreateProgram();
    glAttachShader(m_program, vs);
    glAttachShader(m_program, fs);
    glLinkProgram(m_program);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint success = 0;
    glGetProgramiv(m_program, GL_LINK_STATUS, &success);
    if (success == 0)
    {
        GLchar infoLog[1024];
        glGetProgramInfoLog(m_program, sizeof(infoLog), nullptr, infoLog);
        ENGINE_LOGF("Shader link error: {}", infoLog);
        return false;
    }

    m_locModel = glGetUniformLocation(m_program, "model_matrix");
    m_locView = glGetUniformLocation(m_program, "view");
    m_locProjection = glGetUniformLocation(m_program, "projection");
    m_locSampler = glGetUniformLocation(m_program, "ourTexture");
    m_locUseTexture = glGetUniformLocation(m_program, "use_texture");
    m_locUseFlatColor = glGetUniformLocation(m_program, "use_flat_color");
    m_locFlatColor = glGetUniformLocation(m_program, "flat_color");
    m_locUseMaterialColor = glGetUniformLocation(m_program, "use_material_color");
    m_locMaterialColor = glGetUniformLocation(m_program, "material_color");

    m_checkers = Texture::CreateCheckers();
    m_debug.Init();

    ResizeTarget(800, 600);
    ENGINE_LOG("Renderer initialised");
    return m_fbo != 0;
}

void Renderer::Shutdown()
{
    m_checkers.reset();
    m_debug.Shutdown();
    DestroyTarget();
    glDeleteProgram(m_program);
    m_program = 0;
}

void Renderer::DestroyTarget()
{
    glDeleteFramebuffers(1, &m_fbo);
    glDeleteTextures(1, &m_colorTex);
    glDeleteRenderbuffers(1, &m_depthRbo);
    m_fbo = m_colorTex = m_depthRbo = 0;
}

void Renderer::ResizeTarget(int width, int height)
{
    if (width <= 0 || height <= 0 || (width == m_width && height == m_height))
    {
        return;
    }

    DestroyTarget();
    m_width = width;
    m_height = height;

    glGenTextures(1, &m_colorTex);
    glBindTexture(GL_TEXTURE_2D, m_colorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenRenderbuffers(1, &m_depthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, m_depthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depthRbo);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        ENGINE_LOG("Framebuffer is not complete");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::RenderScene(const Scene& scene, const ComponentCamera& camera)
{
    if (m_fbo == 0)
    {
        return;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glViewport(0, 0, m_width, m_height);
    glClearColor(m_settings.clearColor.r, m_settings.clearColor.g, m_settings.clearColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const auto setCapability = [](GLenum capability, bool enabled)
    {
        if (enabled)
        {
            glEnable(capability);
        }
        else
        {
            glDisable(capability);
        }
    };
    setCapability(GL_DEPTH_TEST, m_settings.depthTest);
    setCapability(GL_CULL_FACE, m_settings.cullFace);
    setCapability(GL_BLEND, m_settings.blend);
    glCullFace(m_settings.cullBackFaces ? GL_BACK : GL_FRONT);
    glFrontFace(m_settings.frontFaceCounterClockwise ? GL_CCW : GL_CW);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPolygonMode(GL_FRONT_AND_BACK, m_settings.wireframe ? GL_LINE : GL_FILL);

    const float aspect = static_cast<float>(m_width) / static_cast<float>(m_height);
    const glm::mat4 view = camera.GetViewMatrix();
    const glm::mat4 projection = camera.GetProjectionMatrix(aspect);

    glUseProgram(m_program);
    glUniformMatrix4fv(m_locView, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(m_locProjection, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform1i(m_locSampler, 0);
    glUniform1i(m_locUseFlatColor, 0);

    m_stats = RenderStats{};
    Frustum cullingFrustum;
    const Frustum* activeFrustum = nullptr;
    std::unordered_set<const GameObject*> visibleStatic;
    const std::unordered_set<const GameObject*>* visibleStaticPtr = nullptr;
    if (m_settings.frustumCulling)
    {
        const ComponentCamera* sceneCamera = FindSceneCamera(scene.GetRoot());
        const bool useSceneCamera = m_settings.cullingSource == CullingSource::SceneCamera && sceneCamera != nullptr;
        cullingFrustum = (useSceneCamera ? *sceneCamera : camera).GetFrustum(aspect);
        activeFrustum = &cullingFrustum;

        if (m_settings.useOctree && !scene.GetOctree().IsEmpty())
        {
            std::vector<GameObject*> candidates;
            scene.GetOctree().Intersect(cullingFrustum, candidates, m_stats.aabbTests);
            for (GameObject* candidate : candidates)
            {
                ++m_stats.aabbTests;
                if (cullingFrustum.Test(candidate->GetWorldAabb()) != FrustumResult::Outside)
                {
                    visibleStatic.insert(candidate);
                }
            }
            visibleStaticPtr = &visibleStatic;
        }
    }

    DrawGameObject(scene.GetRoot(), activeFrustum, visibleStaticPtr);
    DrawSelectionHighlight(scene.GetSelected());
    DrawDebugLines(scene, aspect, activeFrustum);

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glDisable(GL_BLEND);

    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::DrawGameObject(const GameObject& gameObject, const Frustum* cullingFrustum, const std::unordered_set<const GameObject*>* visibleStatic)
{
    if (!gameObject.IsActive())
    {
        return;
    }

    const ComponentMesh* meshComponent = gameObject.GetComponent<ComponentMesh>();
    if (meshComponent != nullptr && meshComponent->IsActive() && meshComponent->GetMesh() != nullptr)
    {
        ++m_stats.meshesTotal;
        bool culled = false;
        if (cullingFrustum != nullptr && gameObject.HasAabb())
        {
            if (visibleStatic != nullptr && gameObject.IsStatic())
            {
                culled = visibleStatic->count(&gameObject) == 0;
            }
            else
            {
                ++m_stats.aabbTests;
                culled = cullingFrustum->Test(gameObject.GetWorldAabb()) == FrustumResult::Outside;
            }
        }
        if (culled)
        {
            ++m_stats.meshesCulled;
        }
        else
        {
            ++m_stats.meshesDrawn;

            const glm::mat4& model = gameObject.GetTransform().GetGlobalMatrix();
            glUniformMatrix4fv(m_locModel, 1, GL_FALSE, glm::value_ptr(model));

            const Texture* texture = nullptr;
            const ComponentTexture* textureComponent = gameObject.GetComponent<ComponentTexture>();
            if (textureComponent != nullptr && textureComponent->IsActive())
            {
                texture = textureComponent->UseCheckers() ? m_checkers.get() : textureComponent->GetTexture().get();
            }

            glUniform1i(m_locUseTexture, texture != nullptr ? 1 : 0);
            const bool useMaterialColor = texture == nullptr && meshComponent->HasColor();
            glUniform1i(m_locUseMaterialColor, useMaterialColor ? 1 : 0);
            if (useMaterialColor)
            {
                glUniform3fv(m_locMaterialColor, 1, glm::value_ptr(meshComponent->GetColor()));
            }
            if (texture != nullptr)
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, texture->GetId());
            }

            meshComponent->GetMesh()->Draw();

            if (texture != nullptr)
            {
                glBindTexture(GL_TEXTURE_2D, 0);
            }

            if (meshComponent->ShowTriangleNormals() || meshComponent->ShowVertexNormals())
            {
                glUniform1i(m_locUseFlatColor, 1);
                if (meshComponent->ShowTriangleNormals())
                {
                    glUniform3f(m_locFlatColor, 0.2f, 0.9f, 1.0f);
                    meshComponent->GetMesh()->DrawTriangleNormals();
                }
                if (meshComponent->ShowVertexNormals())
                {
                    glUniform3f(m_locFlatColor, 1.0f, 0.85f, 0.2f);
                    meshComponent->GetMesh()->DrawVertexNormals();
                }
                glUniform1i(m_locUseFlatColor, 0);
            }
        }
    }

    for (const auto& child : gameObject.GetChildren())
    {
        DrawGameObject(*child, cullingFrustum, visibleStatic);
    }
}

void Renderer::DrawMeshesFlat(const GameObject& gameObject)
{
    if (!gameObject.IsActive())
    {
        return;
    }

    const ComponentMesh* meshComponent = gameObject.GetComponent<ComponentMesh>();
    if (meshComponent != nullptr && meshComponent->IsActive() && meshComponent->GetMesh() != nullptr)
    {
        const glm::mat4& model = gameObject.GetTransform().GetGlobalMatrix();
        glUniformMatrix4fv(m_locModel, 1, GL_FALSE, glm::value_ptr(model));
        meshComponent->GetMesh()->Draw();
    }
    for (const auto& child : gameObject.GetChildren())
    {
        DrawMeshesFlat(*child);
    }
}

void Renderer::DrawSelectionHighlight(const GameObject* selected)
{
    if (!m_settings.highlightSelection || selected == nullptr)
    {
        return;
    }

    glUniform1i(m_locUseFlatColor, 1);
    glUniform3f(m_locFlatColor, 1.0f, 0.6f, 0.1f);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glEnable(GL_POLYGON_OFFSET_LINE);
    glPolygonOffset(-1.0f, -1.0f);
    glDepthFunc(GL_LEQUAL);

    DrawMeshesFlat(*selected);

    glDepthFunc(GL_LESS);
    glDisable(GL_POLYGON_OFFSET_LINE);
    glPolygonMode(GL_FRONT_AND_BACK, m_settings.wireframe ? GL_LINE : GL_FILL);
    glUniform1i(m_locUseFlatColor, 0);
}

void Renderer::DrawDebugLines(const Scene& scene, float aspect, const Frustum* cullingFrustum)
{
    m_debug.Clear();

    if (m_settings.drawCameraFrustums)
    {
        CollectCameraFrustums(scene.GetRoot(), aspect, m_debug);
    }
    if (m_settings.drawAabbs)
    {
        CollectAabbs(scene.GetRoot(), cullingFrustum, m_debug);
    }
    if (m_settings.highlightSelection && scene.GetSelected() != nullptr)
    {
        Aabb box;
        if (scene.GetSelected()->ComputeWorldAabb(box.min, box.max))
        {
            m_debug.AddBox(box, kColorSelectionBox);
        }
    }

    if (m_settings.drawOctree)
    {
        std::vector<Aabb> boxes;
        scene.GetOctree().CollectBoxes(boxes);
        for (const Aabb& box : boxes)
        {
            m_debug.AddBox(box, kColorOctree);
        }
    }
    if (m_settings.drawPickRay && m_hasPickRay)
    {
        m_debug.AddLine(m_pickRay.origin, m_pickRay.origin + m_pickRay.direction * m_pickLength, kColorPickRay);
    }

    if (m_debug.IsEmpty())
    {
        return;
    }

    const glm::mat4 identity(1.0f);
    glUniformMatrix4fv(m_locModel, 1, GL_FALSE, glm::value_ptr(identity));
    glUniform1i(m_locUseFlatColor, 2);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    m_debug.Draw();
    glUniform1i(m_locUseFlatColor, 0);
}
}
