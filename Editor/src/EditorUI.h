#pragma once

#include "AboutWindow.h"
#include "AssetsPanel.h"
#include "CameraInputHandler.h"
#include "ConfigurationPanel.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Engine
{
class Application;
class GameObject;
class Scene;
}

namespace Editor
{
class EditorUI
{
public:
    EditorUI();
    ~EditorUI();

    bool Init(Engine::Application& app);
    void Shutdown();

    void ProcessEvent(const SDL_Event& event);
    void BeginFrame();
    void Draw(Engine::Application& app);
    void EndFrame(Engine::Application& app);

private:
    void UpdateCamera(Engine::Application& app);
    void FocusSelection(Engine::Application& app);
    void HandlePicking(Engine::Application& app);
    void DrawMainMenu(Engine::Application& app);
    void DrawModals(Engine::Application& app);
    void DrawPlaybackPanel(Engine::Application& app);
    void DrawScenePanel(Engine::Application& app);
    void DrawConsolePanel();
    void DrawHierarchyPanel(Engine::Application& app);
    void DrawHierarchyNode(Engine::GameObject& gameObject, Engine::Scene& scene, Engine::GameObject*& toDelete, Engine::GameObject*& addChildTo,
                           Engine::GameObject*& dragged, Engine::GameObject*& dropTarget);
    void DrawInspectorPanel(Engine::Application& app);
    void DrawTransformSection(Engine::Scene& scene, Engine::GameObject& gameObject);
    void DrawMeshSection(Engine::Application& app, Engine::GameObject& gameObject);
    void DrawTextureSection(Engine::Application& app, Engine::GameObject& gameObject);
    void DrawCameraSection(Engine::GameObject& gameObject);

    std::vector<std::string> m_consoleLines;
    CameraInputHandler m_cameraInput;
    ConfigurationPanel m_configurationPanel;
    AssetsPanel m_assetsPanel;
    AboutWindow m_aboutWindow;
    SDL_Window* m_window = nullptr;

    float m_sceneOriginX = 0.0f;
    float m_sceneOriginY = 0.0f;
    float m_sceneSizeX = 0.0f;
    float m_sceneSizeY = 0.0f;

    std::string m_pendingLoadPath;
    char m_saveName[128] = "Scene";
    bool m_openSaveAs = false;
    bool m_openLoadConfirm = false;

    bool m_showScene = true;
    bool m_showConsole = true;
    bool m_showConfiguration = true;
    bool m_showAbout = false;
    bool m_showHierarchy = true;
    bool m_showInspector = true;
    bool m_showAssets = true;
    bool m_showPlayback = true;
    bool m_initialised = false;
};
}
