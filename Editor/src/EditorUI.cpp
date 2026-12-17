#include "EditorUI.h"

#include "ProjectInfo.h"

#include <Engine/Application.h>
#include <Engine/CameraController.h>
#include <Engine/ComponentCamera.h>
#include <Engine/ComponentMesh.h>
#include <Engine/ComponentTexture.h>
#include <Engine/ComponentTransform.h>
#include <Engine/GameObject.h>
#include <Engine/Log.h>
#include <Engine/Primitives.h>
#include <Engine/Scene.h>
#include <Engine/Texture.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <cstdint>
#include <cstdio>

namespace Editor
{
namespace
{
void CreateSceneCamera(Engine::Scene& scene)
{
    Engine::GameObject& gameObject = scene.CreateGameObject("Camera");
    gameObject.AddComponent<Engine::ComponentCamera>();
    gameObject.GetTransform().SetPosition(glm::vec3(0.0f, 1.5f, -6.0f));
    scene.Select(&gameObject);
}

void CreatePrimitive(Engine::Scene& scene, const char* name, std::shared_ptr<Engine::Mesh> mesh)
{
    Engine::GameObject& gameObject = scene.CreateGameObject(name);
    gameObject.AddComponent<Engine::ComponentMesh>(std::move(mesh));
    scene.Select(&gameObject);
}
} // namespace

EditorUI::EditorUI()
{
    Engine::Log::SetSink([this](std::string_view message) { m_consoleLines.emplace_back(message); });
}

EditorUI::~EditorUI()
{
    Engine::Log::SetSink(nullptr);
}

bool EditorUI::Init(Engine::Application& app)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    m_window = app.GetWindow();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui::StyleColorsDark();

    if (!ImGui_ImplSDL3_InitForOpenGL(app.GetWindow(), app.GetGLContext()))
    {
        ENGINE_LOG("ImGui SDL3 backend init failed");
        return false;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 460"))
    {
        ENGINE_LOG("ImGui OpenGL3 backend init failed");
        return false;
    }

    ENGINE_LOGF("ImGui initialised (version {})", IMGUI_VERSION);
    m_initialised = true;
    return true;
}

void EditorUI::Shutdown()
{
    if (!m_initialised)
    {
        return;
    }
    m_cameraInput.ReleaseCapture(m_window);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    m_initialised = false;
}

void EditorUI::ProcessEvent(const SDL_Event& event)
{
    const bool consumed = m_cameraInput.ProcessEvent(event, m_window, ImGui::GetIO().WantTextInput);
    if (!consumed)
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
    }
}

void EditorUI::BeginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void EditorUI::Draw(Engine::Application& app)
{
    UpdateCamera(app);

    DrawMainMenu(app);
    ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

    if (m_showScene)
    {
        DrawScenePanel(app);
    }
    else
    {
        m_cameraInput.SetSceneState(false, 1.0f);
    }
    if (m_showHierarchy)
    {
        DrawHierarchyPanel(app.GetScene());
    }
    if (m_showInspector)
    {
        DrawInspectorPanel(app.GetScene());
    }
    if (m_showConsole)
    {
        DrawConsolePanel();
    }
    if (m_showConfiguration)
    {
        m_configurationPanel.Draw(app, m_showConfiguration, m_cameraInput.IsCapturing());
    }
    if (m_showAbout)
    {
        m_aboutWindow.Draw(app.GetSystemInfo(), m_showAbout);
    }
}

void EditorUI::EndFrame(Engine::Application& app)
{
    ImGui::Render();
    app.ClearBackbuffer();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void EditorUI::UpdateCamera(Engine::Application& app)
{
    if (m_cameraInput.ConsumeFocusRequest())
    {
        FocusSelection(app);
    }
    app.GetEditorCamera().Update(m_cameraInput.BuildInput(), app.DeltaTime());
}

void EditorUI::FocusSelection(Engine::Application& app)
{
    Engine::Scene& scene = app.GetScene();
    const Engine::GameObject* target = scene.GetSelected() != nullptr ? scene.GetSelected() : &scene.GetRoot();

    glm::vec3 boundsMin;
    glm::vec3 boundsMax;
    if (target->ComputeWorldAabb(boundsMin, boundsMax))
    {
        app.GetEditorCamera().Frame((boundsMin + boundsMax) * 0.5f, glm::length(boundsMax - boundsMin) * 0.5f, false, true);
    }
    else
    {
        const glm::vec3 position = glm::vec3(target->GetTransform().GetGlobalMatrix()[3]);
        app.GetEditorCamera().Frame(position, 1.0f, false, true);
    }
}

void EditorUI::DrawMainMenu(Engine::Application& app)
{
    if (!ImGui::BeginMainMenuBar())
    {
        return;
    }

    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem("Exit"))
        {
            app.RequestQuit();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("GameObject"))
    {
        Engine::Scene& scene = app.GetScene();
        if (ImGui::MenuItem("Create Empty"))
        {
            scene.Select(&scene.CreateGameObject("GameObject"));
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Create Cube"))
        {
            CreatePrimitive(scene, "Cube", Engine::Primitives::CreateCube());
        }
        if (ImGui::MenuItem("Create Sphere"))
        {
            CreatePrimitive(scene, "Sphere", Engine::Primitives::CreateSphere());
        }
        if (ImGui::MenuItem("Create Pyramid"))
        {
            CreatePrimitive(scene, "Pyramid", Engine::Primitives::CreatePyramid());
        }
        if (ImGui::MenuItem("Create Cylinder"))
        {
            CreatePrimitive(scene, "Cylinder", Engine::Primitives::CreateCylinder());
        }
        if (ImGui::MenuItem("Create Camera"))
        {
            CreateSceneCamera(scene);
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View"))
    {
        ImGui::MenuItem("Escena", nullptr, &m_showScene);
        ImGui::MenuItem("Jerarquia", nullptr, &m_showHierarchy);
        ImGui::MenuItem("Inspector", nullptr, &m_showInspector);
        ImGui::MenuItem("Consola", nullptr, &m_showConsole);
        ImGui::MenuItem("Configuracion", nullptr, &m_showConfiguration);
        ImGui::MenuItem("About", nullptr, &m_showAbout);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help"))
    {
        if (ImGui::MenuItem("Documentacion del GitHub"))
        {
            ProjectInfo::OpenRepositoryPage("/docs");
        }
        if (ImGui::MenuItem("Reportar un bug"))
        {
            ProjectInfo::OpenRepositoryPage("/issues");
        }
        if (ImGui::MenuItem("Descargar ultimo"))
        {
            ProjectInfo::OpenRepositoryPage("/releases");
        }
        ImGui::Separator();
        ImGui::MenuItem("About", nullptr, &m_showAbout);
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

void EditorUI::DrawScenePanel(Engine::Application& app)
{
    bool hovered = false;
    float viewportHeight = 1.0f;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::Begin("Escena", &m_showScene))
    {
        const ImVec2 size = ImGui::GetContentRegionAvail();
        if (size.x > 1.0f && size.y > 1.0f)
        {
            Engine::Renderer& renderer = app.GetRenderer();
            renderer.ResizeTarget(static_cast<int>(size.x), static_cast<int>(size.y));
            renderer.RenderScene(app.GetScene(), app.GetEditorCamera().GetCamera());

            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const ImTextureID texture = static_cast<ImTextureID>(static_cast<std::uintptr_t>(renderer.TargetTexture()));

            ImGui::Image(texture, size, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

            hovered = ImGui::IsItemHovered();
            viewportHeight = size.y;

            if (m_cameraInput.IsCapturing())
            {
                char text[64];
                std::snprintf(text, sizeof(text), "Camera speed: %.2f", app.GetEditorCamera().GetMoveSpeed());
                ImGui::GetWindowDrawList()->AddText(ImVec2(origin.x + 8.0f, origin.y + 8.0f), IM_COL32(255, 255, 255, 220), text);
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();

    m_cameraInput.SetSceneState(hovered, viewportHeight);
}

void EditorUI::DrawConsolePanel()
{
    if (ImGui::Begin("Consola", &m_showConsole))
    {
        if (ImGui::Button("Clear"))
        {
            m_consoleLines.clear();
        }
        ImGui::Separator();

        if (ImGui::BeginChild("ConsoleScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
        {
            for (const std::string& line : m_consoleLines)
            {
                ImGui::TextUnformatted(line.c_str());
            }
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
            {
                ImGui::SetScrollHereY(1.0f);
            }
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void EditorUI::DrawHierarchyPanel(Engine::Scene& scene)
{
    if (ImGui::Begin("Jerarquia", &m_showHierarchy))
    {
        Engine::GameObject* toDelete = nullptr;
        Engine::GameObject* addChildTo = nullptr;

        for (const auto& child : scene.GetRoot().GetChildren())
        {
            DrawHierarchyNode(scene, *child, toDelete, addChildTo);
        }

        if (toDelete != nullptr)
        {
            scene.Destroy(*toDelete);
        }
        else if (addChildTo != nullptr)
        {
            scene.Select(&scene.CreateGameObject("GameObject", addChildTo));
        }

        if (ImGui::BeginPopupContextWindow("HierarchyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
        {
            if (ImGui::MenuItem("Create Empty"))
            {
                scene.Select(&scene.CreateGameObject("GameObject"));
            }
            ImGui::EndPopup();
        }
    }
    ImGui::End();
}

void EditorUI::DrawHierarchyNode(Engine::Scene& scene, Engine::GameObject& gameObject, Engine::GameObject*& toDelete,
                                 Engine::GameObject*& addChildTo)
{
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (gameObject.GetChildren().empty())
    {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (scene.GetSelected() == &gameObject)
    {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    ImGui::PushID(&gameObject);

    const bool dimmed = !gameObject.IsActive();
    if (dimmed)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    }
    const bool open = ImGui::TreeNodeEx(gameObject.GetName().c_str(), flags);
    if (dimmed)
    {
        ImGui::PopStyleColor();
    }

    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
    {
        scene.Select(&gameObject);
    }

    if (ImGui::BeginPopupContextItem())
    {
        scene.Select(&gameObject);
        if (ImGui::MenuItem("Create Empty Child"))
        {
            addChildTo = &gameObject;
        }
        if (ImGui::MenuItem("Delete"))
        {
            toDelete = &gameObject;
        }
        ImGui::EndPopup();
    }

    if (open)
    {
        for (const auto& child : gameObject.GetChildren())
        {
            DrawHierarchyNode(scene, *child, toDelete, addChildTo);
        }
        ImGui::TreePop();
    }

    ImGui::PopID();
}

void EditorUI::DrawInspectorPanel(Engine::Scene& scene)
{
    if (ImGui::Begin("Inspector", &m_showInspector))
    {
        Engine::GameObject* gameObject = scene.GetSelected();
        if (gameObject == nullptr)
        {
            ImGui::TextDisabled("No GameObject selected");
        }
        else
        {
            bool active = gameObject->IsActive();
            if (ImGui::Checkbox("##active", &active))
            {
                gameObject->SetActive(active);
            }
            ImGui::SameLine();

            char name[128];
            std::snprintf(name, sizeof(name), "%s", gameObject->GetName().c_str());
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputText("##name", name, sizeof(name)))
            {
                gameObject->SetName(name);
            }

            ImGui::Separator();
            DrawTransformSection(*gameObject);
            DrawMeshSection(*gameObject);
            DrawTextureSection(*gameObject);
            DrawCameraSection(*gameObject);
        }
    }
    ImGui::End();
}

void EditorUI::DrawTransformSection(Engine::GameObject& gameObject)
{
    if (!ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    Engine::ComponentTransform& transform = gameObject.GetTransform();

    glm::vec3 position = transform.GetPosition();
    if (ImGui::DragFloat3("Position", &position.x, 0.05f))
    {
        transform.SetPosition(position);
    }

    glm::vec3 rotation = transform.GetEulerDegrees();
    if (ImGui::DragFloat3("Rotation", &rotation.x, 0.5f))
    {
        transform.SetEulerDegrees(rotation);
    }

    glm::vec3 scale = transform.GetScale();
    if (ImGui::DragFloat3("Scale", &scale.x, 0.05f))
    {
        transform.SetScale(scale);
    }
}

void EditorUI::DrawMeshSection(Engine::GameObject& gameObject)
{
    Engine::ComponentMesh* meshComponent = gameObject.GetComponent<Engine::ComponentMesh>();
    if (meshComponent == nullptr || !ImGui::CollapsingHeader("Mesh", ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    bool active = meshComponent->IsActive();
    if (ImGui::Checkbox("Active##mesh", &active))
    {
        meshComponent->SetActive(active);
    }

    const std::shared_ptr<Engine::Mesh>& mesh = meshComponent->GetMesh();
    if (mesh == nullptr)
    {
        ImGui::TextDisabled("No mesh assigned");
        return;
    }

    ImGui::Text("Name: %s", mesh->GetName().c_str());
    ImGui::Text("Vertices: %zu", mesh->GetVertices().size());
    ImGui::Text("Triangles: %zu", mesh->GetTriangleCount());
    ImGui::Text("AABB min: %.2f, %.2f, %.2f", mesh->GetAabbMin().x, mesh->GetAabbMin().y, mesh->GetAabbMin().z);
    ImGui::Text("AABB max: %.2f, %.2f, %.2f", mesh->GetAabbMax().x, mesh->GetAabbMax().y, mesh->GetAabbMax().z);

    ImGui::Separator();
    bool showTriangleNormals = meshComponent->ShowTriangleNormals();
    if (ImGui::Checkbox("Show normals per triangle", &showTriangleNormals))
    {
        meshComponent->SetShowTriangleNormals(showTriangleNormals);
    }
    bool showVertexNormals = meshComponent->ShowVertexNormals();
    if (ImGui::Checkbox("Show normals per vertex", &showVertexNormals))
    {
        meshComponent->SetShowVertexNormals(showVertexNormals);
    }
}

void EditorUI::DrawTextureSection(Engine::GameObject& gameObject)
{
    Engine::ComponentTexture* textureComponent = gameObject.GetComponent<Engine::ComponentTexture>();
    if (textureComponent == nullptr)
    {
        if (gameObject.GetComponent<Engine::ComponentMesh>() != nullptr && ImGui::Button("Add Texture component"))
        {
            gameObject.AddComponent<Engine::ComponentTexture>(std::shared_ptr<Engine::Texture>());
        }
        return;
    }
    if (!ImGui::CollapsingHeader("Texture", ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    bool active = textureComponent->IsActive();
    if (ImGui::Checkbox("Active##texture", &active))
    {
        textureComponent->SetActive(active);
    }

    bool checkers = textureComponent->UseCheckers();
    if (ImGui::Checkbox("Show checkers", &checkers))
    {
        textureComponent->SetUseCheckers(checkers);
    }

    const std::shared_ptr<Engine::Texture>& texture = textureComponent->GetTexture();
    if (texture == nullptr)
    {
        ImGui::TextDisabled("No texture assigned (drop a PNG/DDS on the window)");
        return;
    }

    ImGui::TextWrapped("Path: %s", texture->GetPath().c_str());
    ImGui::Text("Size: %d x %d", texture->GetWidth(), texture->GetHeight());

    const ImTextureID preview = static_cast<ImTextureID>(static_cast<std::uintptr_t>(texture->GetId()));
    ImGui::Image(preview, ImVec2(128.0f, 128.0f), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
}
void EditorUI::DrawCameraSection(Engine::GameObject& gameObject)
{
    Engine::ComponentCamera* camera = gameObject.GetComponent<Engine::ComponentCamera>();
    if (camera == nullptr || !ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    bool active = camera->IsActive();
    if (ImGui::Checkbox("Active##camera", &active))
    {
        camera->SetActive(active);
    }

    float fov = camera->GetFovDegrees();
    if (ImGui::SliderFloat("Vertical FOV", &fov, 30.0f, 120.0f, "%.0f deg"))
    {
        camera->SetFovDegrees(fov);
    }

    float nearPlane = camera->GetNearPlane();
    float farPlane = camera->GetFarPlane();
    bool changed = ImGui::DragFloat("Near plane", &nearPlane, 0.01f, 0.001f, 1000.0f, "%.3f");
    changed |= ImGui::DragFloat("Far plane", &farPlane, 1.0f, 0.01f, 100000.0f, "%.1f");
    if (changed)
    {
        nearPlane = nearPlane < 0.001f ? 0.001f : nearPlane;
        camera->SetClipPlanes(nearPlane, farPlane < nearPlane + 0.01f ? nearPlane + 0.01f : farPlane);
    }
}
}
