#include "Engine/Application.h"

#include "Engine/ComponentMesh.h"
#include "Engine/ComponentTexture.h"
#include "Engine/ComponentTransform.h"
#include "Engine/Log.h"
#include "Engine/ModelImporter.h"
#include "Engine/Primitives.h"
#include "Engine/SceneSerializer.h"
#include "Engine/Texture.h"
#include "GLInclude.h"
#include "PathUtil.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

namespace Engine
{
namespace
{
std::string ToLower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string LowerExtension(const std::string& path)
{
    const std::size_t dot = path.find_last_of('.');
    const std::size_t separator = path.find_last_of("/\\");
    if (dot == std::string::npos || (separator != std::string::npos && dot < separator))
    {
        return {};
    }
    return ToLower(path.substr(dot));
}

int ApplyTexture(GameObject& gameObject, Uid textureUid)
{
    int applied = 0;
    ResourceManager* resources = ResourceManager::Instance();
    if (gameObject.GetComponent<ComponentMesh>() != nullptr && resources != nullptr)
    {
        std::shared_ptr<Texture> texture = resources->AcquireTexture(textureUid);
        if (texture != nullptr)
        {
            if (ComponentTexture* component = gameObject.GetComponent<ComponentTexture>())
            {
                component->SetTexture(texture, textureUid);
            }
            else
            {
                gameObject.AddComponent<ComponentTexture>(texture, textureUid);
            }
            ++applied;
        }
    }
    for (const auto& child : gameObject.GetChildren())
    {
        applied += ApplyTexture(*child, textureUid);
    }
    return applied;
}
}

bool Application::Init(const char* title, int width, int height)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        ENGINE_LOGF("SDL_Init failed: {}", SDL_GetError());
        return false;
    }
    ENGINE_LOGF("SDL initialised (version {}.{}.{})", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION);

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    m_window = SDL_CreateWindow(title, width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (m_window == nullptr)
    {
        ENGINE_LOGF("SDL_CreateWindow failed: {}", SDL_GetError());
        return false;
    }

    m_glContext = SDL_GL_CreateContext(m_window);
    if (m_glContext == nullptr)
    {
        ENGINE_LOGF("SDL_GL_CreateContext failed: {}", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(m_window, m_glContext);
    SDL_GL_SetSwapInterval(1);
    int swapInterval = 0;
    SDL_GL_GetSwapInterval(&swapInterval);
    m_vsync = swapInterval != 0;

#if ENGINE_GLAD_V2
    const int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress));
#else
    const int version = gladLoadGLLoader(reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress));
#endif
    if (version == 0)
    {
        ENGINE_LOG("Error loading OpenGL functions with glad");
        return false;
    }

    ENGINE_LOGF("Vendor: {}", reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    ENGINE_LOGF("Renderer: {}", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    ENGINE_LOGF("OpenGL version: {}", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    ENGINE_LOGF("GLSL version: {}", reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)));

    if (!m_renderer.Init())
    {
        return false;
    }

    ModelImporter::Init();
    Texture::InitLoader();

    m_systemInfo = QuerySystemInfo(m_window);
    ENGINE_LOGF("CPU: {} ({} logical cores, {} MB RAM)", m_systemInfo.cpuName, m_systemInfo.cpuLogicalCores, m_systemInfo.systemRamMb);
    ENGINE_LOGF("CPU features: {}", m_systemInfo.cpuFeatures);
    ENGINE_LOGF("Display: {} {}x{} @ {:.0f} Hz", m_systemInfo.displayName, m_systemInfo.displayWidth, m_systemInfo.displayHeight,
                m_systemInfo.displayRefreshRate);
    ENGINE_LOGF("Libraries: SDL {}, DevIL {}, Assimp {}, GLM {}", m_systemInfo.sdlVersion, m_systemInfo.devilVersion, m_systemInfo.assimpVersion,
                m_systemInfo.glmVersion);

    const char* basePath = SDL_GetBasePath();
    m_resources.Init(std::filesystem::path(basePath != nullptr ? basePath : ""));
    LoadDefaultModel();

    m_lastTicksNs = SDL_GetTicksNS();
    m_running = true;
    return true;
}

void Application::Shutdown()
{
    if (m_glContext != nullptr)
    {
        m_scene.Clear();
        m_playSnapshot.clear();
        m_resources.Shutdown();
        m_renderer.Shutdown();
        SDL_GL_DestroyContext(m_glContext);
        m_glContext = nullptr;
    }
    ModelImporter::Shutdown();
    Texture::ShutdownLoader();
    if (m_window != nullptr)
    {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
    SDL_Quit();
    ENGINE_LOG("Application shut down");
}

void Application::PumpEvents(const std::function<void(const SDL_Event&)>& onEvent)
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (onEvent)
        {
            onEvent(event);
        }
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        {
            m_running = false;
        }
        else if (event.type == SDL_EVENT_DROP_FILE && event.drop.data != nullptr)
        {
            HandleDroppedFile(event.drop.data);
        }
    }
}

void Application::Update()
{
    const std::uint64_t now = SDL_GetTicksNS();
    m_deltaTime = std::min(static_cast<float>(now - m_lastTicksNs) / 1.0e9f, 0.1f);
    m_lastTicksNs = now;
    RecordFrame(m_deltaTime);
    UpdateClock();

    m_scene.Update();
}

void Application::UpdateClock()
{
    m_clock.realDeltaTime = m_deltaTime;
    m_clock.realTime += m_deltaTime;

    float gameDelta = 0.0f;
    if (m_playState == PlayState::Playing)
    {
        gameDelta = m_deltaTime * m_clock.timeScale;
        ++m_clock.frameCount;
    }
    else if (m_playState == PlayState::Paused && m_stepRequested)
    {
        gameDelta = (1.0f / 60.0f) * m_clock.timeScale;
        ++m_clock.frameCount;
    }
    m_stepRequested = false;

    m_clock.deltaTime = gameDelta;
    m_clock.time += gameDelta;
}

void Application::SetTimeScale(float timeScale)
{
    m_clock.timeScale = std::clamp(timeScale, 0.0f, 8.0f);
}

void Application::Play()
{
    if (m_playState == PlayState::Stopped)
    {
        m_playSnapshot = SceneSerializer::SaveToString(m_scene);
        m_clock.frameCount = 0;
        m_clock.time = 0.0f;
        m_clock.deltaTime = 0.0f;
        m_playState = PlayState::Playing;
        ENGINE_LOG("Play: the scene state was saved");
    }
    else if (m_playState == PlayState::Paused)
    {
        m_playState = PlayState::Playing;
    }
}

void Application::Pause()
{
    if (m_playState == PlayState::Playing)
    {
        m_playState = PlayState::Paused;
    }
    else if (m_playState == PlayState::Paused)
    {
        m_playState = PlayState::Playing;
    }
}

void Application::Stop()
{
    if (m_playState == PlayState::Stopped)
    {
        return;
    }
    m_playState = PlayState::Stopped;
    SceneSerializer::LoadFromString(m_scene, m_playSnapshot);
    m_clock.frameCount = 0;
    m_clock.time = 0.0f;
    m_clock.deltaTime = 0.0f;
    ENGINE_LOG("Stop: the initial scene state was restored");
}

void Application::Step()
{
    if (m_playState == PlayState::Paused)
    {
        m_stepRequested = true;
    }
}

bool Application::SaveScene(const std::string& utf8Path)
{
    const bool ok = SceneSerializer::SaveToFile(m_scene, utf8Path);
    if (ok)
    {
        m_scenePath = utf8Path;
    }
    return ok;
}

bool Application::LoadScene(const std::string& utf8Path)
{
    if (m_playState != PlayState::Stopped)
    {
        Stop();
    }
    const bool ok = SceneSerializer::LoadFromFile(m_scene, utf8Path);
    if (ok)
    {
        m_scenePath = utf8Path;
    }
    return ok;
}

bool Application::ImportAndInstantiate(const std::string& utf8Path)
{
    const Uid uid = m_resources.ImportFile(utf8Path);
    return uid != 0 && InstantiateModel(uid) != nullptr;
}

GameObject* Application::InstantiateModel(Uid modelUid)
{
    Json description;
    if (!m_resources.ReadModelDescription(modelUid, description))
    {
        ENGINE_LOG("The model description could not be read from the Library");
        return nullptr;
    }

    const Json& nodes = description.At("Nodes");
    if (nodes.Size() == 0)
    {
        return nullptr;
    }

    std::vector<GameObject*> created(nodes.Size(), nullptr);
    for (std::size_t i = 0; i < nodes.Size(); ++i)
    {
        const Json& node = nodes.Item(i);
        const int parentIndex = node.At("Parent").AsInt(-1);
        GameObject* parent = &m_scene.GetRoot();
        if (parentIndex >= 0 && static_cast<std::size_t>(parentIndex) < i && created[static_cast<std::size_t>(parentIndex)] != nullptr)
        {
            parent = created[static_cast<std::size_t>(parentIndex)];
        }

        GameObject& gameObject = parent->CreateChild(node.At("Name").AsString());
        created[i] = &gameObject;
        gameObject.SetStatic(true);

        ComponentTransform& transform = gameObject.GetTransform();
        const Json& translation = node.At("Translation");
        const Json& rotation = node.At("Rotation");
        const Json& scale = node.At("Scale");
        if (translation.Size() >= 3)
        {
            transform.SetPosition(glm::vec3(translation.Item(0).AsFloat(), translation.Item(1).AsFloat(), translation.Item(2).AsFloat()));
        }
        if (rotation.Size() >= 4)
        {
            transform.SetRotation(glm::quat(rotation.Item(3).AsFloat(1.0f), rotation.Item(0).AsFloat(), rotation.Item(1).AsFloat(), rotation.Item(2).AsFloat()));
        }
        if (scale.Size() >= 3)
        {
            transform.SetScale(glm::vec3(scale.Item(0).AsFloat(1.0f), scale.Item(1).AsFloat(1.0f), scale.Item(2).AsFloat(1.0f)));
        }

        const Uid meshUid = node.At("Mesh").AsUint();
        if (meshUid != 0)
        {
            if (std::shared_ptr<Mesh> mesh = m_resources.AcquireMesh(meshUid))
            {
                ComponentMesh& meshComponent = gameObject.AddComponent<ComponentMesh>(mesh, meshUid);
                const Json& color = node.At("Color");
                if (color.Size() >= 3)
                {
                    meshComponent.SetColor(glm::vec3(color.Item(0).AsFloat(), color.Item(1).AsFloat(), color.Item(2).AsFloat()));
                }
            }
        }
        const Uid textureUid = node.At("Texture").AsUint();
        if (textureUid != 0)
        {
            if (std::shared_ptr<Texture> texture = m_resources.AcquireTexture(textureUid))
            {
                gameObject.AddComponent<ComponentTexture>(texture, textureUid);
            }
        }
    }

    GameObject* root = created.front();
    root->SetName(description.At("Name").AsString());

    m_scene.MarkOctreeDirty();
    m_scene.Update();
    m_scene.Select(root);

    glm::vec3 boundsMin;
    glm::vec3 boundsMax;
    if (root->ComputeWorldAabb(boundsMin, boundsMax))
    {
        m_editorCamera.Frame((boundsMin + boundsMax) * 0.5f, glm::length(boundsMax - boundsMin) * 0.5f, true, false);
    }
    ENGINE_LOGF("Model '{}' added to the scene", root->GetName());
    return root;
}

int Application::ApplyTextureToSelection(Uid textureUid)
{
    GameObject* selected = m_scene.GetSelected();
    return selected != nullptr ? ApplyTexture(*selected, textureUid) : 0;
}

const PickResult& Application::PickAndSelect(const Ray& ray, float missLength)
{
    m_lastPick = PickGameObject(m_scene, ray, m_renderer.GetSettings().useOctree);
    m_scene.Select(m_lastPick.gameObject);
    m_renderer.SetPickRay(ray, m_lastPick.gameObject != nullptr ? m_lastPick.distance : missLength);
    return m_lastPick;
}

void Application::LoadDefaultModel()
{
    Uid chosen = 0;
    for (const auto& entry : m_resources.GetResources())
    {
        const Resource& resource = entry.second;
        if (resource.type != ResourceType::Model)
        {
            continue;
        }
        if (chosen == 0)
        {
            chosen = resource.uid;
        }
        if (ToLower(resource.assetsFile).find("environment") != std::string::npos)
        {
            chosen = resource.uid;
            break;
        }
    }

    if (chosen != 0 && InstantiateModel(chosen) != nullptr)
    {
        return;
    }

    ENGINE_LOG("No model found in Assets: creating a cube instead");
    GameObject& cube = m_scene.CreateGameObject("Cube");
    cube.AddComponent<ComponentMesh>(Primitives::CreateCube(), 0, "Cube");
}

void Application::HandleDroppedFile(const std::string& utf8Path)
{
    ENGINE_LOGF("File dropped: {}", utf8Path);

    const std::string extension = LowerExtension(utf8Path);
    if (extension == ".fbx")
    {
        ImportAndInstantiate(utf8Path);
    }
    else if (extension == ".png" || extension == ".dds" || extension == ".tga" || extension == ".jpg" || extension == ".jpeg" || extension == ".bmp")
    {
        const Uid uid = m_resources.ImportFile(utf8Path);
        if (uid == 0)
        {
            return;
        }
        if (m_scene.GetSelected() == nullptr)
        {
            ENGINE_LOG("Texture imported. Select a GameObject and drop it again to apply it");
            return;
        }
        ENGINE_LOGF("Texture applied to {} GameObject(s)", ApplyTextureToSelection(uid));
    }
    else
    {
        ENGINE_LOGF("Unsupported file type '{}'", extension);
    }
}

void Application::ClearBackbuffer()
{
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(m_window, &width, &height);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.08f, 0.08f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Application::Present()
{
    SDL_GL_SwapWindow(m_window);
    LimitFrameRate();
}

void Application::RecordFrame(float deltaTime)
{
    if (deltaTime <= 0.0f)
    {
        return;
    }
    const float fps = 1.0f / deltaTime;
    m_frameHistory.fps[static_cast<std::size_t>(m_frameHistory.offset)] = fps;
    m_frameHistory.frameMs[static_cast<std::size_t>(m_frameHistory.offset)] = deltaTime * 1000.0f;
    m_frameHistory.offset = (m_frameHistory.offset + 1) % FrameHistory::kSamples;
    m_frameHistory.currentFps = m_frameHistory.currentFps <= 0.0f ? fps : m_frameHistory.currentFps + (fps - m_frameHistory.currentFps) * 0.1f;
}

void Application::LimitFrameRate()
{
    if (m_fpsLimit <= 0)
    {
        return;
    }
    const std::uint64_t targetNs = 1'000'000'000ull / static_cast<std::uint64_t>(m_fpsLimit);
    const std::uint64_t elapsedNs = SDL_GetTicksNS() - m_lastTicksNs;
    if (elapsedNs < targetNs)
    {
        SDL_DelayNS(targetNs - elapsedNs);
    }
}

void Application::GetWindowSize(int& width, int& height) const
{
    SDL_GetWindowSizeInPixels(m_window, &width, &height);
}

void Application::SetWindowSize(int width, int height)
{
    SDL_SetWindowSize(m_window, std::max(width, 320), std::max(height, 240));
}

bool Application::IsFullscreen() const
{
    return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void Application::SetFullscreen(bool fullscreen)
{
    SDL_SetWindowFullscreen(m_window, fullscreen);
}

bool Application::IsResizable() const
{
    return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_RESIZABLE) != 0;
}

void Application::SetResizable(bool resizable)
{
    SDL_SetWindowResizable(m_window, resizable);
}

bool Application::IsBordered() const
{
    return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_BORDERLESS) == 0;
}

void Application::SetBordered(bool bordered)
{
    SDL_SetWindowBordered(m_window, bordered);
}

void Application::SetVSync(bool vsync)
{
    if (SDL_GL_SetSwapInterval(vsync ? 1 : 0))
    {
        m_vsync = vsync;
    }
    else
    {
        ENGINE_LOGF("Could not change VSync: {}", SDL_GetError());
    }
}

float Application::TimeSeconds() const
{
    return static_cast<float>(SDL_GetTicks()) / 1000.0f;
}

MemoryInfo Application::QueryMemory() const
{
    return QueryMemoryInfo();
}
}
