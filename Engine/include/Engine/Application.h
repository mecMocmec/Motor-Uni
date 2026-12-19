#pragma once

#include "Engine/CameraController.h"
#include "Engine/Picking.h"
#include "Engine/Renderer.h"
#include "Engine/ResourceManager.h"
#include "Engine/Scene.h"
#include "Engine/SystemInfo.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>

namespace Engine
{
struct FrameHistory
{
    static constexpr int kSamples = 120;
    std::array<float, kSamples> fps{};
    std::array<float, kSamples> frameMs{};
    int offset = 0;
    float currentFps = 0.0f;
};

enum class PlayState
{
    Stopped,
    Playing,
    Paused
};

struct GameClock
{
    std::uint64_t frameCount = 0;
    float time = 0.0f;
    float deltaTime = 0.0f;
    float timeScale = 1.0f;
    float realTime = 0.0f;
    float realDeltaTime = 0.0f;
};

class Application
{
public:
    bool Init(const char* title, int width, int height);
    void Shutdown();

    void PumpEvents(const std::function<void(const SDL_Event&)>& onEvent);

    void Update();
    void ClearBackbuffer();
    void Present();

    bool IsRunning() const { return m_running; }
    void RequestQuit() { m_running = false; }

    float TimeSeconds() const;
    float DeltaTime() const { return m_deltaTime; }

    void GetWindowSize(int& width, int& height) const;
    void SetWindowSize(int width, int height);
    bool IsFullscreen() const;
    void SetFullscreen(bool fullscreen);
    bool IsResizable() const;
    void SetResizable(bool resizable);
    bool IsBordered() const;
    void SetBordered(bool bordered);
    bool IsVSync() const { return m_vsync; }
    void SetVSync(bool vsync);
    int GetFpsLimit() const { return m_fpsLimit; }
    void SetFpsLimit(int fps) { m_fpsLimit = fps; }

    const FrameHistory& GetFrameHistory() const { return m_frameHistory; }
    const SystemInfo& GetSystemInfo() const { return m_systemInfo; }
    MemoryInfo QueryMemory() const;

    SDL_Window* GetWindow() const { return m_window; }
    SDL_GLContext GetGLContext() const { return m_glContext; }
    Renderer& GetRenderer() { return m_renderer; }
    Scene& GetScene() { return m_scene; }
    CameraController& GetEditorCamera() { return m_editorCamera; }
    ResourceManager& GetResources() { return m_resources; }

    bool ImportAndInstantiate(const std::string& utf8Path);
    GameObject* InstantiateModel(Uid modelUid);
    int ApplyTextureToSelection(Uid textureUid);

    bool SaveScene(const std::string& utf8Path);
    bool LoadScene(const std::string& utf8Path);
    const std::string& GetScenePath() const { return m_scenePath; }

    PlayState GetPlayState() const { return m_playState; }
    const GameClock& GetClock() const { return m_clock; }
    void SetTimeScale(float timeScale);
    void Play();
    void Pause();
    void Stop();
    void Step();

    const PickResult& PickAndSelect(const Ray& ray, float missLength);
    const PickResult& GetLastPick() const { return m_lastPick; }

private:
    void LoadDefaultModel();
    void HandleDroppedFile(const std::string& utf8Path);
    void RecordFrame(float deltaTime);
    void UpdateClock();
    void LimitFrameRate();

    SDL_Window* m_window = nullptr;
    SDL_GLContext m_glContext = nullptr;
    Renderer m_renderer;
    ResourceManager m_resources;
    Scene m_scene;
    CameraController m_editorCamera;

    std::uint64_t m_lastTicksNs = 0;
    float m_deltaTime = 0.016f;
    FrameHistory m_frameHistory;
    SystemInfo m_systemInfo;
    bool m_vsync = true;
    int m_fpsLimit = 0;
    bool m_running = false;

    std::string m_scenePath;
    PlayState m_playState = PlayState::Stopped;
    GameClock m_clock;
    std::string m_playSnapshot;
    bool m_stepRequested = false;
    PickResult m_lastPick;
};
}
