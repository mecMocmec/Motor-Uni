#include "AssetsPanel.h"

#include "PathText.h"

#include <Engine/Application.h>
#include <Engine/ResourceManager.h>

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <system_error>
#include <vector>

namespace Editor
{
namespace fs = std::filesystem;

namespace
{
std::string LowerAscii(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

float ToMb(std::uint64_t bytes)
{
    return static_cast<float>(static_cast<double>(bytes) / (1024.0 * 1024.0));
}
}

bool AssetsPanel::ConsumeSceneRequest(std::string& utf8Path)
{
    if (m_requestedScene.empty())
    {
        return false;
    }
    utf8Path = m_requestedScene;
    m_requestedScene.clear();
    return true;
}

void AssetsPanel::Draw(Engine::Application& app, bool& open)
{
    ImGui::SetNextWindowSize(ImVec2(480.0f, 620.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Assets", &open))
    {
        Engine::ResourceManager& resources = app.GetResources();

        if (ImGui::Button("Refresh"))
        {
            resources.ScanAssets();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Drop FBX, PNG, TGA or DDS files on the window to import them");

        ImGui::Separator();
        if (ImGui::BeginChild("AssetsTree", ImVec2(0.0f, 220.0f), ImGuiChildFlags_Borders))
        {
            DrawDirectory(app, resources.GetAssetsRoot());
        }
        ImGui::EndChild();

        DrawDetails(app);
        DrawResourcesTable(app);
    }
    ImGui::End();
}

void AssetsPanel::DrawDirectory(Engine::Application& app, const fs::path& directory)
{
    Engine::ResourceManager& resources = app.GetResources();

    std::error_code error;
    std::vector<fs::directory_entry> entries;
    for (const auto& entry : fs::directory_iterator(directory, error))
    {
        entries.push_back(entry);
    }
    std::sort(entries.begin(), entries.end(),
              [](const fs::directory_entry& a, const fs::directory_entry& b)
              {
                  std::error_code ignored;
                  const bool aDirectory = a.is_directory(ignored);
                  const bool bDirectory = b.is_directory(ignored);
                  if (aDirectory != bDirectory)
                  {
                      return aDirectory;
                  }
                  return LowerAscii(PathToUtf8(a.path().filename())) < LowerAscii(PathToUtf8(b.path().filename()));
              });

    for (const fs::directory_entry& entry : entries)
    {
        const std::string name = PathToUtf8(entry.path().filename());
        ImGui::PushID(name.c_str());

        if (entry.is_directory(error))
        {
            if (ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen))
            {
                DrawDirectory(app, entry.path());
                ImGui::TreePop();
            }
            ImGui::PopID();
            continue;
        }

        const std::string extension = LowerAscii(PathToUtf8(entry.path().extension()));
        if (extension == ".meta")
        {
            ImGui::PopID();
            continue;
        }

        std::string relative = PathToUtf8(entry.path().lexically_relative(resources.GetAssetsRoot()));
        std::replace(relative.begin(), relative.end(), '\\', '/');
        const Engine::Uid uid = resources.FindAssetByPath(relative);
        const Engine::Resource* resource = resources.Find(uid);

        const std::string fullPath = PathToUtf8(entry.path());
        const bool isScene = extension == ".scene";
        const bool selected = (uid != 0 && uid == m_selectedAsset) || (isScene && fullPath == m_selectedScene);

        std::string label = name;
        if (resource != nullptr)
        {
            label += std::string("  [") + Engine::ToString(resource->type) + "]";
        }
        else if (isScene)
        {
            label += "  [Scene]";
        }

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (selected)
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }
        ImGui::TreeNodeEx(label.c_str(), flags);

        if (ImGui::IsItemClicked())
        {
            m_selectedAsset = uid;
            m_selectedScene = isScene ? fullPath : std::string();
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            if (resource != nullptr && resource->type == Engine::ResourceType::Model)
            {
                app.InstantiateModel(uid);
            }
            else if (isScene)
            {
                m_requestedScene = fullPath;
            }
        }

        if (resource != nullptr && ImGui::BeginDragDropSource())
        {
            const char* payloadType = resource->type == Engine::ResourceType::Model ? "ASSET_MODEL" : "RESOURCE_TEXTURE";
            ImGui::SetDragDropPayload(payloadType, &uid, sizeof(uid));
            ImGui::TextUnformatted(name.c_str());
            ImGui::EndDragDropSource();
        }
        ImGui::PopID();
    }
}

void AssetsPanel::DrawDetails(Engine::Application& app)
{
    Engine::ResourceManager& resources = app.GetResources();

    if (!m_selectedScene.empty())
    {
        ImGui::SeparatorText("Scene file");
        ImGui::TextWrapped("%s", m_selectedScene.c_str());
        if (ImGui::Button("Load scene"))
        {
            m_requestedScene = m_selectedScene;
        }
        return;
    }

    Engine::Resource* asset = resources.FindMutable(m_selectedAsset);
    if (asset == nullptr)
    {
        m_selectedAsset = 0;
        ImGui::TextDisabled("Select an asset to see its import options");
        return;
    }

    ImGui::SeparatorText("Asset");
    ImGui::Text("Name: %s", asset->name.c_str());
    ImGui::Text("Type: %s", Engine::ToString(asset->type));
    ImGui::Text("UID: %u", asset->uid);
    ImGui::TextWrapped("Library file: %s", asset->libraryFile.c_str());
    ImGui::Text("References: %d  (%s)", asset->referenceCount, (asset->mesh != nullptr || asset->texture != nullptr) ? "in memory" : "not loaded");

    Engine::ImportSettings& settings = asset->settings;
    if (asset->type == Engine::ResourceType::Texture)
    {
        int wrap = static_cast<int>(settings.wrap);
        const char* wrapItems[] = {"Repeat", "Mirrored repeat", "Clamp to edge", "Clamp to border"};
        if (ImGui::Combo("Wrap", &wrap, wrapItems, 4))
        {
            settings.wrap = static_cast<Engine::TextureWrap>(wrap);
        }
        int minFilter = static_cast<int>(settings.minFilter);
        const char* minItems[] = {"Nearest", "Linear", "Nearest mipmap nearest", "Linear mipmap nearest", "Nearest mipmap linear", "Linear mipmap linear"};
        if (ImGui::Combo("Minification filter", &minFilter, minItems, 6))
        {
            settings.minFilter = static_cast<Engine::TextureMinFilter>(minFilter);
        }
        int magFilter = static_cast<int>(settings.magFilter);
        const char* magItems[] = {"Nearest", "Linear"};
        if (ImGui::Combo("Magnification filter", &magFilter, magItems, 2))
        {
            settings.magFilter = static_cast<Engine::TextureMagFilter>(magFilter);
        }
        ImGui::Checkbox("Flip X", &settings.flipX);
        ImGui::Checkbox("Flip Y", &settings.flipY);
    }
    else if (asset->type == Engine::ResourceType::Model)
    {
        ImGui::DragFloat("Global scale", &settings.globalScale, 0.01f, 0.0001f, 10000.0f, "%.4f", ImGuiSliderFlags_Logarithmic);
        ImGui::Checkbox("Z-up to Y-up (rotate -90 on X)", &settings.zUpToYUp);
        ImGui::Checkbox("Ignore cameras and lights", &settings.ignoreCamerasAndLights);
    }

    if (ImGui::Button("Apply (reimport)"))
    {
        resources.Reimport(asset->uid);
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete asset"))
    {
        m_confirmDelete = true;
        ImGui::OpenPopup("Delete asset?");
    }

    if (ImGui::BeginPopupModal("Delete asset?", &m_confirmDelete, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped("The file, its .meta and its Library files will be deleted.");
        if (ImGui::Button("Delete"))
        {
            resources.DeleteAsset(asset->uid);
            m_selectedAsset = 0;
            m_confirmDelete = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            m_confirmDelete = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
        if (m_selectedAsset == 0)
        {
            return;
        }
    }

    if (asset->type == Engine::ResourceType::Model && !asset->meshUids.empty())
    {
        ImGui::SeparatorText("Meshes (drag them to the Inspector)");
        for (const Engine::Uid meshUid : asset->meshUids)
        {
            const Engine::Resource* mesh = resources.Find(meshUid);
            if (mesh == nullptr)
            {
                continue;
            }
            char label[192];
            std::snprintf(label, sizeof(label), "%s  (refs %d)##%u", mesh->name.c_str(), mesh->referenceCount, mesh->uid);
            ImGui::Selectable(label);
            if (ImGui::BeginDragDropSource())
            {
                const Engine::Uid payloadUid = mesh->uid;
                ImGui::SetDragDropPayload("RESOURCE_MESH", &payloadUid, sizeof(payloadUid));
                ImGui::TextUnformatted(mesh->name.c_str());
                ImGui::EndDragDropSource();
            }
        }
    }
}

void AssetsPanel::DrawResourcesTable(Engine::Application& app)
{
    if (!ImGui::CollapsingHeader("Resources (reference counts)"))
    {
        return;
    }

    const Engine::ResourceManager& resources = app.GetResources();
    ImGui::Text("%zu resources registered", resources.GetResources().size());
    if (ImGui::BeginTable("resources", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY,
                          ImVec2(0.0f, 220.0f)))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("UID");
        ImGui::TableSetupColumn("Type");
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 3.0f);
        ImGui::TableSetupColumn("Refs");
        ImGui::TableSetupColumn("Memory");
        ImGui::TableHeadersRow();
        for (const auto& entry : resources.GetResources())
        {
            const Engine::Resource& resource = entry.second;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%u", resource.uid);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(Engine::ToString(resource.type));
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(resource.name.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%d", resource.referenceCount);
            ImGui::TableNextColumn();
            if (resource.mesh != nullptr)
            {
                ImGui::Text("loaded");
            }
            else if (resource.texture != nullptr)
            {
                ImGui::Text("%.2f MB", ToMb(resource.texture->GetGpuBytes()));
            }
            else
            {
                ImGui::TextDisabled("-");
            }
        }
        ImGui::EndTable();
    }
}
}
