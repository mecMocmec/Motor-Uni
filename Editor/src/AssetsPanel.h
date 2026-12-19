#pragma once

#include <Engine/Uid.h>

#include <filesystem>
#include <string>

namespace Engine
{
class Application;
}

namespace Editor
{
class AssetsPanel
{
public:
    void Draw(Engine::Application& app, bool& open);
    bool ConsumeSceneRequest(std::string& utf8Path);

private:
    void DrawDirectory(Engine::Application& app, const std::filesystem::path& directory);
    void DrawDetails(Engine::Application& app);
    void DrawResourcesTable(Engine::Application& app);

    Engine::Uid m_selectedAsset = 0;
    std::string m_selectedScene;
    std::string m_requestedScene;
    bool m_confirmDelete = false;
};
}
