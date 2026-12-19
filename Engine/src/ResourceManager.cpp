#include "Engine/ResourceManager.h"

#include "Engine/ImageData.h"
#include "Engine/ImportedModel.h"
#include "Engine/Log.h"
#include "Engine/MeshData.h"
#include "Engine/ModelImporter.h"
#include "PathUtil.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>

namespace Engine
{
namespace fs = std::filesystem;

namespace
{
ResourceManager* g_instance = nullptr;

std::string LowerAscii(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

ResourceType TypeFromExtension(const std::string& lowerExtension)
{
    if (lowerExtension == ".fbx")
    {
        return ResourceType::Model;
    }
    if (lowerExtension == ".png" || lowerExtension == ".tga" || lowerExtension == ".dds" || lowerExtension == ".jpg" || lowerExtension == ".jpeg" ||
        lowerExtension == ".bmp")
    {
        return ResourceType::Texture;
    }
    return ResourceType::Unknown;
}

Json SettingsToJson(const ImportSettings& settings)
{
    Json json = Json::MakeObject();
    json.Set("minFilter", static_cast<int>(settings.minFilter));
    json.Set("magFilter", static_cast<int>(settings.magFilter));
    json.Set("wrap", static_cast<int>(settings.wrap));
    json.Set("flipX", settings.flipX);
    json.Set("flipY", settings.flipY);
    json.Set("globalScale", settings.globalScale);
    json.Set("zUpToYUp", settings.zUpToYUp);
    json.Set("ignoreCamerasAndLights", settings.ignoreCamerasAndLights);
    return json;
}

ImportSettings SettingsFromJson(const Json& json)
{
    ImportSettings settings;
    settings.minFilter = static_cast<TextureMinFilter>(std::clamp(json.At("minFilter").AsInt(static_cast<int>(settings.minFilter)), 0, 5));
    settings.magFilter = static_cast<TextureMagFilter>(std::clamp(json.At("magFilter").AsInt(static_cast<int>(settings.magFilter)), 0, 1));
    settings.wrap = static_cast<TextureWrap>(std::clamp(json.At("wrap").AsInt(static_cast<int>(settings.wrap)), 0, 3));
    settings.flipX = json.At("flipX").AsBool(false);
    settings.flipY = json.At("flipY").AsBool(false);
    settings.globalScale = json.At("globalScale").AsFloat(1.0f);
    settings.zUpToYUp = json.At("zUpToYUp").AsBool(false);
    settings.ignoreCamerasAndLights = json.At("ignoreCamerasAndLights").AsBool(true);
    return settings;
}

TextureSettings ToTextureSettings(const ImportSettings& settings)
{
    TextureSettings texture;
    texture.wrap = settings.wrap;
    texture.minFilter = settings.minFilter;
    texture.magFilter = settings.magFilter;
    texture.anisotropy = Texture::GetSettings().anisotropy;
    return texture;
}

Json Vec3ToJson(const glm::vec3& value)
{
    Json json = Json::MakeArray();
    json.Push(value.x);
    json.Push(value.y);
    json.Push(value.z);
    return json;
}

bool ReadTextFile(const fs::path& path, std::string& out)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    out = buffer.str();
    return true;
}

bool WriteTextFile(const fs::path& path, const std::string& text)
{
    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    file << text;
    return static_cast<bool>(file);
}

fs::path MetaPath(const fs::path& assetFile)
{
    return fs::path(assetFile.native() + fs::path(".meta").native());
}

std::string LibraryFileFor(const Resource& resource)
{
    switch (resource.type)
    {
    case ResourceType::Texture:
        return "Textures/" + std::to_string(resource.uid) + ".tex";
    case ResourceType::Model:
        return "Models/" + std::to_string(resource.uid) + ".model";
    case ResourceType::Mesh:
        return "Meshes/" + std::to_string(resource.uid) + ".mesh";
    default:
        return {};
    }
}
}

const char* ToString(ResourceType type)
{
    switch (type)
    {
    case ResourceType::Texture:
        return "Texture";
    case ResourceType::Mesh:
        return "Mesh";
    case ResourceType::Model:
        return "Model";
    default:
        return "Unknown";
    }
}

ResourceManager* ResourceManager::Instance()
{
    return g_instance;
}

bool ResourceManager::Init(const fs::path& baseDirectory)
{
    g_instance = this;
    m_assetsRoot = baseDirectory / "Assets";
    m_libraryRoot = baseDirectory / "Library";

    std::error_code error;
    fs::create_directories(m_assetsRoot / "Resources", error);
    fs::create_directories(m_libraryRoot / "Meshes", error);
    fs::create_directories(m_libraryRoot / "Textures", error);
    fs::create_directories(m_libraryRoot / "Models", error);

    ModelImporter::SetResourcesRoot(ToUtf8(m_assetsRoot));
    ENGINE_LOGF("Assets folder: {}", ToUtf8(m_assetsRoot));
    ENGINE_LOGF("Library folder: {}", ToUtf8(m_libraryRoot));
    ScanAssets();
    return true;
}

void ResourceManager::Shutdown()
{
    for (auto& entry : m_resources)
    {
        entry.second.mesh.reset();
        entry.second.texture.reset();
    }
    m_resources.clear();
    m_assetByPath.clear();
    if (g_instance == this)
    {
        g_instance = nullptr;
    }
}

const Resource* ResourceManager::Find(Uid uid) const
{
    const auto it = m_resources.find(uid);
    return it != m_resources.end() ? &it->second : nullptr;
}

Resource* ResourceManager::FindMutable(Uid uid)
{
    const auto it = m_resources.find(uid);
    return it != m_resources.end() ? &it->second : nullptr;
}

Uid ResourceManager::FindAssetByPath(const std::string& relativePath) const
{
    const auto it = m_assetByPath.find(relativePath);
    return it != m_assetByPath.end() ? it->second : 0;
}

std::vector<const Resource*> ResourceManager::GetByType(ResourceType type) const
{
    std::vector<const Resource*> result;
    for (const auto& entry : m_resources)
    {
        if (entry.second.type == type)
        {
            result.push_back(&entry.second);
        }
    }
    return result;
}

bool ResourceManager::IsInsideAssets(const fs::path& file) const
{
    const fs::path relative = file.lexically_relative(m_assetsRoot);
    return !relative.empty() && *relative.begin() != "..";
}

std::string ResourceManager::RelativePath(const fs::path& file) const
{
    std::string text = ToUtf8(file.lexically_relative(m_assetsRoot));
    std::replace(text.begin(), text.end(), '\\', '/');
    return text;
}

fs::path ResourceManager::AssetPath(const Resource& asset) const
{
    return m_assetsRoot / FromUtf8(asset.assetsFile);
}

void ResourceManager::ScanAssets()
{
    std::vector<fs::path> textures;
    std::vector<fs::path> models;

    std::error_code error;
    for (const auto& entry : fs::recursive_directory_iterator(m_assetsRoot, error))
    {
        if (!entry.is_regular_file(error))
        {
            continue;
        }
        const ResourceType type = TypeFromExtension(LowerAscii(ToUtf8(entry.path().extension())));
        if (type == ResourceType::Texture)
        {
            textures.push_back(entry.path());
        }
        else if (type == ResourceType::Model)
        {
            models.push_back(entry.path());
        }
    }

    for (const fs::path& file : textures)
    {
        EnsureImported(file);
    }
    for (const fs::path& file : models)
    {
        EnsureImported(file);
    }
    RemoveStaleAssets();

    ENGINE_LOGF("Assets scanned: {} textures, {} models, {} resources in total", textures.size(), models.size(), m_resources.size());
}

bool ResourceManager::ReadMeta(const fs::path& assetFile, Resource& asset)
{
    std::string text;
    if (!ReadTextFile(MetaPath(assetFile), text))
    {
        return false;
    }
    Json meta;
    std::string parseError;
    if (!Json::Parse(text, meta, parseError) || meta.At("uid").AsUint() == 0)
    {
        ENGINE_LOGF("Invalid meta file for '{}' ({}), it will be regenerated", asset.assetsFile, parseError);
        return false;
    }

    asset.uid = meta.At("uid").AsUint();
    asset.settings = SettingsFromJson(meta.At("settings"));

    const Json& meshes = meta.At("meshes");
    for (std::size_t i = 0; i < meshes.Size(); ++i)
    {
        Resource mesh;
        mesh.uid = meshes.Item(i).At("uid").AsUint();
        mesh.type = ResourceType::Mesh;
        mesh.name = meshes.Item(i).At("name").AsString();
        mesh.ownerUid = asset.uid;
        mesh.libraryFile = LibraryFileFor(mesh);
        if (mesh.uid != 0)
        {
            asset.meshUids.push_back(mesh.uid);
            m_resources[mesh.uid] = std::move(mesh);
        }
    }
    return true;
}

void ResourceManager::WriteMeta(const Resource& asset) const
{
    Json meta = Json::MakeObject();
    meta.Set("uid", asset.uid);
    meta.Set("type", ToString(asset.type));
    meta.Set("settings", SettingsToJson(asset.settings));

    if (asset.type == ResourceType::Model)
    {
        Json meshes = Json::MakeArray();
        for (const Uid meshUid : asset.meshUids)
        {
            const Resource* mesh = Find(meshUid);
            Json entry = Json::MakeObject();
            entry.Set("uid", meshUid);
            entry.Set("name", mesh != nullptr ? mesh->name : std::string());
            meshes.Push(std::move(entry));
        }
        meta.Set("meshes", std::move(meshes));
    }

    if (!WriteTextFile(MetaPath(AssetPath(asset)), meta.Dump()))
    {
        ENGINE_LOGF("Could not write the meta file of '{}'", asset.assetsFile);
    }
}

bool ResourceManager::IsLibraryComplete(const Resource& asset) const
{
    std::error_code error;
    if (asset.libraryFile.empty() || !fs::exists(m_libraryRoot / FromUtf8(asset.libraryFile), error))
    {
        return false;
    }
    if (asset.type == ResourceType::Model)
    {
        if (asset.meshUids.empty())
        {
            return false;
        }
        for (const Uid meshUid : asset.meshUids)
        {
            const Resource* mesh = Find(meshUid);
            if (mesh == nullptr || !fs::exists(m_libraryRoot / FromUtf8(mesh->libraryFile), error))
            {
                return false;
            }
        }
    }
    return true;
}

Uid ResourceManager::EnsureImported(const fs::path& file)
{
    const std::string relative = RelativePath(file);

    const auto known = m_assetByPath.find(relative);
    if (known != m_assetByPath.end())
    {
        Resource& existing = m_resources[known->second];
        if (!IsLibraryComplete(existing))
        {
            BuildLibrary(existing);
            WriteMeta(existing);
        }
        return existing.uid;
    }

    Resource asset;
    asset.type = TypeFromExtension(LowerAscii(ToUtf8(file.extension())));
    asset.name = ToUtf8(file.filename());
    asset.assetsFile = relative;

    const bool hadMeta = ReadMeta(file, asset);
    if (!hadMeta)
    {
        asset.uid = GenerateUid();
    }
    asset.libraryFile = LibraryFileFor(asset);

    const Uid uid = asset.uid;
    m_resources[uid] = std::move(asset);
    m_assetByPath[relative] = uid;

    Resource& stored = m_resources[uid];
    if (!hadMeta || !IsLibraryComplete(stored))
    {
        if (!BuildLibrary(stored))
        {
            ENGINE_LOGF("Could not import '{}'", stored.assetsFile);
        }
        WriteMeta(stored);
    }
    return uid;
}

bool ResourceManager::BuildLibrary(Resource& asset)
{
    switch (asset.type)
    {
    case ResourceType::Texture:
        return BuildTexture(asset);
    case ResourceType::Model:
        return BuildModel(asset);
    default:
        return false;
    }
}

bool ResourceManager::BuildTexture(Resource& asset)
{
    ImageData image;
    if (!Texture::Decode(ToUtf8(AssetPath(asset)), image))
    {
        return false;
    }
    FlipImage(image, asset.settings.flipX, asset.settings.flipY);
    if (!SaveImageFile(m_libraryRoot / FromUtf8(asset.libraryFile), image))
    {
        ENGINE_LOGF("Could not write '{}'", asset.libraryFile);
        return false;
    }
    if (asset.texture != nullptr)
    {
        asset.texture->Update(image, ToTextureSettings(asset.settings));
    }
    ENGINE_LOGF("Texture '{}' imported ({}x{})", asset.name, image.width, image.height);
    return true;
}

Uid ResourceManager::FindOrImportTexture(const std::string& utf8Path)
{
    const fs::path file = FromUtf8(utf8Path);
    if (IsInsideAssets(file))
    {
        const auto known = m_assetByPath.find(RelativePath(file));
        return known != m_assetByPath.end() ? known->second : EnsureImported(file);
    }
    return ImportFile(utf8Path);
}

bool ResourceManager::BuildModel(Resource& asset)
{
    ImportedModel imported;
    if (!ModelImporter::Import(ToUtf8(AssetPath(asset)), asset.settings, imported))
    {
        return false;
    }

    std::vector<Uid> meshUids;
    for (std::size_t i = 0; i < imported.meshes.size(); ++i)
    {
        const Uid uid = i < asset.meshUids.size() ? asset.meshUids[i] : GenerateUid();
        meshUids.push_back(uid);

        Resource& meshResource = m_resources[uid];
        meshResource.uid = uid;
        meshResource.type = ResourceType::Mesh;
        meshResource.name = imported.meshes[i].name;
        meshResource.ownerUid = asset.uid;
        meshResource.libraryFile = LibraryFileFor(meshResource);

        if (!SaveMeshFile(m_libraryRoot / FromUtf8(meshResource.libraryFile), imported.meshes[i]))
        {
            ENGINE_LOGF("Could not write '{}'", meshResource.libraryFile);
            return false;
        }
        if (meshResource.mesh != nullptr)
        {
            meshResource.mesh->SetData(imported.meshes[i].vertices, imported.meshes[i].indices);
        }
    }
    for (std::size_t i = imported.meshes.size(); i < asset.meshUids.size(); ++i)
    {
        RemoveMeshResource(asset.meshUids[i]);
    }
    asset.meshUids = meshUids;

    std::map<std::string, Uid> textureUids;
    Json nodes = Json::MakeArray();
    for (const ImportedNode& node : imported.nodes)
    {
        Json entry = Json::MakeObject();
        entry.Set("Name", node.name);
        entry.Set("Parent", node.parent);
        entry.Set("Translation", Vec3ToJson(node.position));

        Json rotation = Json::MakeArray();
        rotation.Push(node.rotation.x);
        rotation.Push(node.rotation.y);
        rotation.Push(node.rotation.z);
        rotation.Push(node.rotation.w);
        entry.Set("Rotation", std::move(rotation));
        entry.Set("Scale", Vec3ToJson(node.scale));

        Uid meshUid = 0;
        Uid textureUid = 0;
        if (node.meshIndex >= 0)
        {
            meshUid = meshUids[static_cast<std::size_t>(node.meshIndex)];
            const std::string& textureFile = imported.meshTextureFiles[static_cast<std::size_t>(node.meshIndex)];
            if (!textureFile.empty())
            {
                const auto cached = textureUids.find(textureFile);
                if (cached == textureUids.end())
                {
                    textureUid = FindOrImportTexture(textureFile);
                    textureUids[textureFile] = textureUid;
                }
                else
                {
                    textureUid = cached->second;
                }
            }
        }
        entry.Set("Mesh", meshUid);
        entry.Set("Texture", textureUid);
        if (node.meshIndex >= 0)
        {
            const glm::vec4& color = imported.meshColors[static_cast<std::size_t>(node.meshIndex)];
            if (color.a > 0.0f)
            {
                entry.Set("Color", Vec3ToJson(glm::vec3(color)));
            }
        }
        nodes.Push(std::move(entry));
    }

    Json model = Json::MakeObject();
    model.Set("Name", imported.name);
    model.Set("Nodes", std::move(nodes));
    if (!WriteTextFile(m_libraryRoot / FromUtf8(asset.libraryFile), model.Dump()))
    {
        ENGINE_LOGF("Could not write '{}'", asset.libraryFile);
        return false;
    }

    ENGINE_LOGF("Model '{}' imported: {} nodes, {} meshes, {} textures", asset.name, imported.nodes.size(), imported.meshes.size(), textureUids.size());
    return true;
}

Uid ResourceManager::ImportFile(const std::string& utf8Path)
{
    const fs::path source = FromUtf8(utf8Path);
    std::error_code error;
    if (!fs::is_regular_file(source, error))
    {
        ENGINE_LOGF("File not found: '{}'", utf8Path);
        return 0;
    }
    if (TypeFromExtension(LowerAscii(ToUtf8(source.extension()))) == ResourceType::Unknown)
    {
        ENGINE_LOGF("Unsupported file type: '{}'", utf8Path);
        return 0;
    }

    fs::path destination = source;
    bool overwritten = false;
    if (!IsInsideAssets(source))
    {
        destination = m_assetsRoot / "Resources" / source.filename();
        overwritten = fs::exists(destination, error);
        fs::create_directories(destination.parent_path(), error);
        fs::copy_file(source, destination, fs::copy_options::overwrite_existing, error);
        if (error)
        {
            ENGINE_LOGF("Could not copy '{}' into the Assets folder", utf8Path);
            return 0;
        }
        if (TypeFromExtension(LowerAscii(ToUtf8(source.extension()))) == ResourceType::Model)
        {
            std::vector<fs::path> folders = {source.parent_path(), source.parent_path().parent_path() / "textures", source.parent_path() / "textures"};
            for (const fs::path& folder : folders)
            {
                if (folder.empty() || !fs::is_directory(folder, error))
                {
                    continue;
                }
                for (const auto& entry : fs::directory_iterator(folder, error))
                {
                    const std::string extension = LowerAscii(ToUtf8(entry.path().extension()));
                    const bool isImage = extension == ".png" || extension == ".tga" || extension == ".jpg" || extension == ".jpeg" || extension == ".bmp" || extension == ".dds";
                    if (entry.is_regular_file(error) && isImage)
                    {
                        const fs::path target = destination.parent_path() / entry.path().filename();
                        if (!fs::exists(target, error))
                        {
                            fs::copy_file(entry.path(), target, error);
                        }
                    }
                }
            }
        }
    }

    const Uid uid = EnsureImported(destination);
    if (overwritten && uid != 0)
    {
        Reimport(uid);
    }
    return uid;
}

bool ResourceManager::Reimport(Uid assetUid)
{
    Resource* asset = FindMutable(assetUid);
    if (asset == nullptr || (asset->type != ResourceType::Texture && asset->type != ResourceType::Model))
    {
        return false;
    }
    const bool ok = BuildLibrary(*asset);
    WriteMeta(*asset);
    return ok;
}

void ResourceManager::RemoveMeshResource(Uid meshUid)
{
    const auto it = m_resources.find(meshUid);
    if (it == m_resources.end())
    {
        return;
    }
    std::error_code error;
    fs::remove(m_libraryRoot / FromUtf8(it->second.libraryFile), error);
    m_resources.erase(it);
}

void ResourceManager::RemoveRecords(Uid assetUid, bool deleteAssetFiles)
{
    const auto it = m_resources.find(assetUid);
    if (it == m_resources.end())
    {
        return;
    }

    const std::vector<Uid> meshUids = it->second.meshUids;
    for (const Uid meshUid : meshUids)
    {
        RemoveMeshResource(meshUid);
    }

    std::error_code error;
    const fs::path assetFile = AssetPath(it->second);
    if (!it->second.libraryFile.empty())
    {
        fs::remove(m_libraryRoot / FromUtf8(it->second.libraryFile), error);
    }
    if (deleteAssetFiles)
    {
        fs::remove(assetFile, error);
        fs::remove(MetaPath(assetFile), error);
    }
    m_assetByPath.erase(it->second.assetsFile);
    m_resources.erase(it);
}

bool ResourceManager::DeleteAsset(Uid assetUid)
{
    const Resource* asset = Find(assetUid);
    if (asset == nullptr || asset->assetsFile.empty())
    {
        return false;
    }
    if (asset->referenceCount > 0)
    {
        ENGINE_LOGF("Warning: '{}' is still referenced {} time(s) in the scene", asset->name, asset->referenceCount);
    }
    ENGINE_LOGF("Asset '{}' deleted (its Library files too)", asset->name);
    RemoveRecords(assetUid, true);
    return true;
}

void ResourceManager::RemoveStaleAssets()
{
    std::vector<Uid> stale;
    std::error_code error;
    for (const auto& entry : m_assetByPath)
    {
        if (!fs::exists(m_assetsRoot / FromUtf8(entry.first), error))
        {
            stale.push_back(entry.second);
        }
    }
    for (const Uid uid : stale)
    {
        ENGINE_LOG("An asset file disappeared: its Library files are removed");
        RemoveRecords(uid, false);
    }
}

std::shared_ptr<Mesh> ResourceManager::AcquireMesh(Uid uid)
{
    Resource* resource = FindMutable(uid);
    if (resource == nullptr || resource->type != ResourceType::Mesh)
    {
        return nullptr;
    }
    if (resource->mesh == nullptr)
    {
        MeshData data;
        if (!LoadMeshFile(m_libraryRoot / FromUtf8(resource->libraryFile), data))
        {
            ENGINE_LOGF("Could not read the mesh file '{}'", resource->libraryFile);
            return nullptr;
        }
        resource->mesh = Mesh::Create(data.name, std::move(data.vertices), std::move(data.indices));
    }
    ++resource->referenceCount;
    return resource->mesh;
}

std::shared_ptr<Texture> ResourceManager::AcquireTexture(Uid uid)
{
    Resource* resource = FindMutable(uid);
    if (resource == nullptr || resource->type != ResourceType::Texture)
    {
        return nullptr;
    }
    if (resource->texture == nullptr)
    {
        ImageData image;
        if (!LoadImageFile(m_libraryRoot / FromUtf8(resource->libraryFile), image))
        {
            ENGINE_LOGF("Could not read the texture file '{}'", resource->libraryFile);
            return nullptr;
        }
        resource->texture = Texture::CreateFromImage(resource->assetsFile, image, ToTextureSettings(resource->settings));
    }
    if (resource->texture != nullptr)
    {
        ++resource->referenceCount;
    }
    return resource->texture;
}

void ResourceManager::Release(Uid uid)
{
    Resource* resource = FindMutable(uid);
    if (resource == nullptr || resource->referenceCount <= 0)
    {
        return;
    }
    --resource->referenceCount;
    if (resource->referenceCount == 0)
    {
        resource->mesh.reset();
        resource->texture.reset();
    }
}

bool ResourceManager::ReadModelDescription(Uid modelUid, Json& out) const
{
    const Resource* model = Find(modelUid);
    if (model == nullptr || model->type != ResourceType::Model)
    {
        return false;
    }
    std::string text;
    if (!ReadTextFile(m_libraryRoot / FromUtf8(model->libraryFile), text))
    {
        return false;
    }
    std::string error;
    return Json::Parse(text, out, error);
}
}
