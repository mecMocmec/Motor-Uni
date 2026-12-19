#include "EditorUI.h"

#include "PathText.h"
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
#include <Engine/ResourceManager.h>
#include <Engine/Scene.h>
#include <Engine/Texture.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace Editor
{
namespace fs = std::filesystem;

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
    gameObject.AddComponent<Engine::ComponentMesh>(std::move(mesh), 0, name);
    scene.Select(&gameObject);
}

std::string SanitizeFileName(std::string name)
{
    for (char& c : name)
    {
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
        {
            c = '_';
        }
    }
    return name.empty() ? "Untitled" : name;
}

std::string FileNameOf(const std::string& utf8Path)
{
    return PathToUtf8(PathFromUtf8(utf8Path).filename());
}
}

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
    HandlePicking(app);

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
        DrawHierarchyPanel(app);
    }
    if (m_showInspector)
    {
        DrawInspectorPanel(app);
    }
    if (m_showAssets)
    {
        m_assetsPanel.Draw(app, m_showAssets);
        std::string scenePath;
        if (m_assetsPanel.ConsumeSceneRequest(scenePath))
        {
            m_pendingLoadPath = scenePath;
            m_openLoadConfirm = true;
        }
    }
    if (m_showPlayback)
    {
        DrawPlaybackPanel(app);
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
    DrawModals(app);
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

void EditorUI::HandlePicking(Engine::Application& app)
{
    if (!m_cameraInput.ConsumeClick() || m_sceneSizeX <= 1.0f || m_sceneSizeY <= 1.0f)
    {
        return;
    }

    const ImVec2 mouse = ImGui::GetMousePos();
    const float x = (mouse.x - m_sceneOriginX) / m_sceneSizeX;
    const float y = (mouse.y - m_sceneOriginY) / m_sceneSizeY;
    if (x < 0.0f || x > 1.0f || y < 0.0f || y > 1.0f)
    {
        return;
    }

    const float aspect = m_sceneSizeX / m_sceneSizeY;
    const Engine::Ray ray = app.GetEditorCamera().GetCamera().ScreenRay(x * 2.0f - 1.0f, 1.0f - y * 2.0f, aspect);
    const Engine::PickResult& result = app.PickAndSelect(ray, 100.0f);
    if (result.gameObject != nullptr)
    {
        ENGINE_LOGF("Picked '{}' ({} AABB tests, {} triangle tests)", result.gameObject->GetName(), result.aabbTests, result.triangleTests);
    }
    else
    {
        ENGINE_LOGF("Nothing picked ({} AABB tests)", result.aabbTests);
    }
}

void EditorUI::DrawMainMenu(Engine::Application& app)
{
    if (!ImGui::BeginMainMenuBar())
    {
        return;
    }
    Engine::Scene& scene = app.GetScene();

    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem("Save Scene"))
        {
            if (app.GetScenePath().empty())
            {
                m_openSaveAs = true;
            }
            else
            {
                app.SaveScene(app.GetScenePath());
            }
        }
        if (ImGui::MenuItem("Save Scene As..."))
        {
            m_openSaveAs = true;
        }
        if (ImGui::BeginMenu("Load Scene"))
        {
            bool any = false;
            std::error_code error;
            const fs::path scenesFolder = app.GetResources().GetAssetsRoot() / "Scenes";
            for (const auto& entry : fs::directory_iterator(scenesFolder, error))
            {
                if (entry.path().extension() != ".scene")
                {
                    continue;
                }
                any = true;
                const std::string path = PathToUtf8(entry.path());
                if (ImGui::MenuItem(FileNameOf(path).c_str()))
                {
                    m_pendingLoadPath = path;
                    m_openLoadConfirm = true;
                }
            }
            if (!any)
            {
                ImGui::TextDisabled("No scenes saved yet");
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Exit"))
        {
            app.RequestQuit();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("GameObject"))
    {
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
        ImGui::MenuItem("Scene", nullptr, &m_showScene);
        ImGui::MenuItem("Hierarchy", nullptr, &m_showHierarchy);
        ImGui::MenuItem("Inspector", nullptr, &m_showInspector);
        ImGui::MenuItem("Assets", nullptr, &m_showAssets);
        ImGui::MenuItem("Playback", nullptr, &m_showPlayback);
        ImGui::MenuItem("Console", nullptr, &m_showConsole);
        ImGui::MenuItem("Configuration", nullptr, &m_showConfiguration);
        ImGui::MenuItem("About", nullptr, &m_showAbout);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help"))
    {
        if (ImGui::MenuItem("GitHub Documentation"))
        {
            ProjectInfo::OpenRepositoryPage("/docs");
        }
        if (ImGui::MenuItem("Report a Bug"))
        {
            ProjectInfo::OpenRepositoryPage("/issues");
        }
        if (ImGui::MenuItem("Download Latest"))
        {
            ProjectInfo::OpenRepositoryPage("/releases");
        }
        ImGui::Separator();
        ImGui::MenuItem("About", nullptr, &m_showAbout);
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

void EditorUI::DrawModals(Engine::Application& app)
{
    if (m_openSaveAs)
    {
        ImGui::OpenPopup("Save Scene As");
        m_openSaveAs = false;
    }
    if (m_openLoadConfirm)
    {
        ImGui::OpenPopup("Discard current scene?");
        m_openLoadConfirm = false;
    }

    if (ImGui::BeginPopupModal("Save Scene As", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("The scene is saved in Assets/Scenes");
        ImGui::InputText("Name", m_saveName, sizeof(m_saveName));
        if (ImGui::Button("Save"))
        {
            const fs::path path = app.GetResources().GetAssetsRoot() / "Scenes" / (SanitizeFileName(m_saveName) + ".scene");
            app.SaveScene(PathToUtf8(path));
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopupModal("Discard current scene?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped("Loading '%s' discards the current scene. Continue?", FileNameOf(m_pendingLoadPath).c_str());
        if (ImGui::Button("Load"))
        {
            app.LoadScene(m_pendingLoadPath);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void EditorUI::DrawPlaybackPanel(Engine::Application& app)
{
    if (ImGui::Begin("Playback", &m_showPlayback))
    {
        const Engine::PlayState state = app.GetPlayState();

        if (state == Engine::PlayState::Stopped)
        {
            if (ImGui::Button("Play"))
            {
                app.Play();
            }
        }
        else if (ImGui::Button("Stop"))
        {
            app.Stop();
        }

        ImGui::SameLine();
        ImGui::BeginDisabled(state == Engine::PlayState::Stopped);
        if (ImGui::Button(state == Engine::PlayState::Paused ? "Resume" : "Pause"))
        {
            app.Pause();
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        ImGui::BeginDisabled(state != Engine::PlayState::Paused);
        if (ImGui::Button("Step"))
        {
            app.Step();
        }
        ImGui::EndDisabled();

        const Engine::GameClock& clock = app.GetClock();
        float timeScale = clock.timeScale;
        if (ImGui::SliderFloat("Time scale", &timeScale, 0.0f, 4.0f, "%.2f"))
        {
            app.SetTimeScale(timeScale);
        }

        const char* stateText = state == Engine::PlayState::Playing ? "Playing" : (state == Engine::PlayState::Paused ? "Paused" : "Stopped");
        ImGui::Text("State: %s", stateText);
        ImGui::Text("Game clock: %.2f s   dt %.4f s   frames %llu", clock.time, clock.deltaTime, static_cast<unsigned long long>(clock.frameCount));
        ImGui::Text("Real clock: %.2f s   dt %.4f s", clock.realTime, clock.realDeltaTime);
        ImGui::TextDisabled("Stop restores the scene as it was when Play was pressed");
    }
    ImGui::End();
}

void EditorUI::DrawScenePanel(Engine::Application& app)
{
    bool hovered = false;
    float viewportHeight = 1.0f;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::Begin("Scene", &m_showScene))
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
            m_sceneOriginX = origin.x;
            m_sceneOriginY = origin.y;
            m_sceneSizeX = size.x;
            m_sceneSizeY = size.y;

            if (ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_MODEL"))
                {
                    app.InstantiateModel(*static_cast<const Engine::Uid*>(payload->Data));
                }
                ImGui::EndDragDropTarget();
            }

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
    if (ImGui::Begin("Console", &m_showConsole))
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

void EditorUI::DrawHierarchyPanel(Engine::Application& app)
{
    Engine::Scene& scene = app.GetScene();
    if (ImGui::Begin("Hierarchy", &m_showHierarchy))
    {
        Engine::GameObject* toDelete = nullptr;
        Engine::GameObject* addChildTo = nullptr;
        Engine::GameObject* dragged = nullptr;
        Engine::GameObject* dropTarget = nullptr;

        for (const auto& child : scene.GetRoot().GetChildren())
        {
            DrawHierarchyNode(*child, scene, toDelete, addChildTo, dragged, dropTarget);
        }

        const float remaining = std::max(24.0f, ImGui::GetContentRegionAvail().y);
        ImGui::InvisibleButton("##hierarchy_root_drop", ImVec2(-1.0f, remaining));
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("GAMEOBJECT"))
            {
                dragged = *static_cast<Engine::GameObject* const*>(payload->Data);
                dropTarget = &scene.GetRoot();
            }
            ImGui::EndDragDropTarget();
        }
        if (ImGui::BeginPopupContextItem("HierarchyContext"))
        {
            if (ImGui::MenuItem("Create Empty"))
            {
                scene.Select(&scene.CreateGameObject("GameObject"));
            }
            ImGui::EndPopup();
        }

        if (toDelete != nullptr)
        {
            scene.Destroy(*toDelete);
        }
        else if (addChildTo != nullptr)
        {
            scene.Select(&scene.CreateGameObject("GameObject", addChildTo));
        }
        else if (dragged != nullptr && dropTarget != nullptr)
        {
            scene.Reparent(*dragged, *dropTarget);
        }
    }
    ImGui::End();
}

void EditorUI::DrawHierarchyNode(Engine::GameObject& gameObject, Engine::Scene& scene, Engine::GameObject*& toDelete, Engine::GameObject*& addChildTo,
                                 Engine::GameObject*& dragged, Engine::GameObject*& dropTarget)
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

    if (ImGui::BeginDragDropSource())
    {
        Engine::GameObject* pointer = &gameObject;
        ImGui::SetDragDropPayload("GAMEOBJECT", &pointer, sizeof(pointer));
        ImGui::TextUnformatted(gameObject.GetName().c_str());
        ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("GAMEOBJECT"))
        {
            dragged = *static_cast<Engine::GameObject* const*>(payload->Data);
            dropTarget = &gameObject;
        }
        ImGui::EndDragDropTarget();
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
            DrawHierarchyNode(*child, scene, toDelete, addChildTo, dragged, dropTarget);
        }
        ImGui::TreePop();
    }

    ImGui::PopID();
}

void EditorUI::DrawInspectorPanel(Engine::Application& app)
{
    Engine::Scene& scene = app.GetScene();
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
                scene.MarkOctreeDirty();
            }
            ImGui::SameLine();

            char name[128];
            std::snprintf(name, sizeof(name), "%s", gameObject->GetName().c_str());
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputText("##name", name, sizeof(name)))
            {
                gameObject->SetName(name);
            }

            bool isStatic = gameObject->IsStatic();
            if (ImGui::Checkbox("Static", &isStatic))
            {
                gameObject->SetStatic(isStatic);
                scene.MarkOctreeDirty();
            }
            ImGui::SameLine();
            ImGui::TextDisabled("UID %u", gameObject->GetUid());

            ImGui::Separator();
            DrawTransformSection(scene, *gameObject);
            DrawMeshSection(app, *gameObject);
            DrawTextureSection(app, *gameObject);
            DrawCameraSection(*gameObject);
        }
    }
    ImGui::End();
}

void EditorUI::DrawTransformSection(Engine::Scene& scene, Engine::GameObject& gameObject)
{
    if (!ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    Engine::ComponentTransform& transform = gameObject.GetTransform();
    bool changed = false;

    glm::vec3 position = transform.GetPosition();
    if (ImGui::DragFloat3("Position", &position.x, 0.05f))
    {
        transform.SetPosition(position);
        changed = true;
    }

    glm::vec3 rotation = transform.GetEulerDegrees();
    if (ImGui::DragFloat3("Rotation", &rotation.x, 0.5f))
    {
        transform.SetEulerDegrees(rotation);
        changed = true;
    }

    glm::vec3 scale = transform.GetScale();
    if (ImGui::DragFloat3("Scale", &scale.x, 0.05f))
    {
        transform.SetScale(scale);
        changed = true;
    }

    if (changed)
    {
        scene.MarkOctreeDirty();
    }
}

void EditorUI::DrawMeshSection(Engine::Application& app, Engine::GameObject& gameObject)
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

    Engine::ResourceManager& resources = app.GetResources();
    const std::shared_ptr<Engine::Mesh>& mesh = meshComponent->GetMesh();

    const std::string preview = mesh != nullptr ? mesh->GetName() : std::string("None");
    if (ImGui::BeginCombo("Mesh resource", preview.c_str()))
    {
        for (const Engine::Resource* resource : resources.GetByType(Engine::ResourceType::Mesh))
        {
            char label[192];
            std::snprintf(label, sizeof(label), "%s##%u", resource->name.c_str(), resource->uid);
            if (ImGui::Selectable(label, resource->uid == meshComponent->GetMeshUid()))
            {
                if (std::shared_ptr<Engine::Mesh> chosen = resources.AcquireMesh(resource->uid))
                {
                    meshComponent->SetMesh(std::move(chosen), resource->uid);
                    app.GetScene().MarkOctreeDirty();
                }
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("RESOURCE_MESH"))
        {
            const Engine::Uid uid = *static_cast<const Engine::Uid*>(payload->Data);
            if (std::shared_ptr<Engine::Mesh> chosen = resources.AcquireMesh(uid))
            {
                meshComponent->SetMesh(std::move(chosen), uid);
                app.GetScene().MarkOctreeDirty();
            }
        }
        ImGui::EndDragDropTarget();
    }

    const std::shared_ptr<Engine::Mesh>& current = meshComponent->GetMesh();
    if (current == nullptr)
    {
        ImGui::TextDisabled("No mesh assigned");
        return;
    }

    ImGui::Text("Name: %s", current->GetName().c_str());
    ImGui::Text("Vertices: %zu", current->GetVertices().size());
    ImGui::Text("Triangles: %zu", current->GetTriangleCount());
    ImGui::Text("AABB min: %.2f, %.2f, %.2f", current->GetAabbMin().x, current->GetAabbMin().y, current->GetAabbMin().z);
    ImGui::Text("AABB max: %.2f, %.2f, %.2f", current->GetAabbMax().x, current->GetAabbMax().y, current->GetAabbMax().z);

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

void EditorUI::DrawTextureSection(Engine::Application& app, Engine::GameObject& gameObject)
{
    Engine::ComponentTexture* textureComponent = gameObject.GetComponent<Engine::ComponentTexture>();
    if (textureComponent == nullptr)
    {
        if (gameObject.GetComponent<Engine::ComponentMesh>() != nullptr && ImGui::Button("Add Texture component"))
        {
            gameObject.AddComponent<Engine::ComponentTexture>(std::shared_ptr<Engine::Texture>(), 0);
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

    Engine::ResourceManager& resources = app.GetResources();
    const Engine::Resource* currentResource = resources.Find(textureComponent->GetTextureUid());
    const std::string preview = currentResource != nullptr ? currentResource->name : std::string("None");
    if (ImGui::BeginCombo("Texture resource", preview.c_str()))
    {
        if (ImGui::Selectable("None", textureComponent->GetTextureUid() == 0))
        {
            textureComponent->SetTexture(nullptr, 0);
        }
        for (const Engine::Resource* resource : resources.GetByType(Engine::ResourceType::Texture))
        {
            char label[192];
            std::snprintf(label, sizeof(label), "%s##%u", resource->name.c_str(), resource->uid);
            if (ImGui::Selectable(label, resource->uid == textureComponent->GetTextureUid()))
            {
                if (std::shared_ptr<Engine::Texture> chosen = resources.AcquireTexture(resource->uid))
                {
                    textureComponent->SetTexture(std::move(chosen), resource->uid);
                }
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("RESOURCE_TEXTURE"))
        {
            const Engine::Uid uid = *static_cast<const Engine::Uid*>(payload->Data);
            if (std::shared_ptr<Engine::Texture> chosen = resources.AcquireTexture(uid))
            {
                textureComponent->SetTexture(std::move(chosen), uid);
            }
        }
        ImGui::EndDragDropTarget();
    }

    const std::shared_ptr<Engine::Texture>& texture = textureComponent->GetTexture();
    if (texture == nullptr)
    {
        ImGui::TextDisabled("No texture assigned (pick one or drag it from Assets)");
        return;
    }

    ImGui::TextWrapped("Path: %s", texture->GetPath().c_str());
    ImGui::Text("Size: %d x %d", texture->GetWidth(), texture->GetHeight());

    const ImTextureID preview2 = static_cast<ImTextureID>(static_cast<std::uintptr_t>(texture->GetId()));
    ImGui::Image(preview2, ImVec2(128.0f, 128.0f), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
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
        nearPlane = std::max(nearPlane, 0.001f);
        camera->SetClipPlanes(nearPlane, std::max(farPlane, nearPlane + 0.01f));
    }
}
}
