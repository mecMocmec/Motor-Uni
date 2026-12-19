#pragma once

#include "Engine/ImportSettings.h"
#include "Engine/Json.h"
#include "Engine/Mesh.h"
#include "Engine/Texture.h"
#include "Engine/Uid.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Engine
{
enum class ResourceType
{
    Unknown,
    Texture,
    Mesh,
    Model
};

const char* ToString(ResourceType type);

struct Resource
{
    Uid uid = 0;
    ResourceType type = ResourceType::Unknown;
    std::string name;
    std::string assetsFile;
    std::string libraryFile;
    Uid ownerUid = 0;
    ImportSettings settings;
    std::vector<Uid> meshUids;
    int referenceCount = 0;
    std::shared_ptr<Mesh> mesh;
    std::shared_ptr<Texture> texture;
};

class ResourceManager
{
public:
    static ResourceManager* Instance();

    bool Init(const std::filesystem::path& baseDirectory);
    void Shutdown();

    void ScanAssets();
    Uid ImportFile(const std::string& utf8Path);
    bool Reimport(Uid assetUid);
    bool DeleteAsset(Uid assetUid);

    const std::map<Uid, Resource>& GetResources() const { return m_resources; }
    const Resource* Find(Uid uid) const;
    Resource* FindMutable(Uid uid);
    Uid FindAssetByPath(const std::string& relativePath) const;
    std::vector<const Resource*> GetByType(ResourceType type) const;

    std::shared_ptr<Mesh> AcquireMesh(Uid uid);
    std::shared_ptr<Texture> AcquireTexture(Uid uid);
    void Release(Uid uid);

    bool ReadModelDescription(Uid modelUid, Json& out) const;

    const std::filesystem::path& GetAssetsRoot() const { return m_assetsRoot; }
    const std::filesystem::path& GetLibraryRoot() const { return m_libraryRoot; }

private:
    Uid EnsureImported(const std::filesystem::path& file);
    bool BuildLibrary(Resource& asset);
    bool BuildTexture(Resource& asset);
    bool BuildModel(Resource& asset);
    Uid FindOrImportTexture(const std::string& utf8Path);
    bool IsLibraryComplete(const Resource& asset) const;
    bool IsInsideAssets(const std::filesystem::path& file) const;
    std::string RelativePath(const std::filesystem::path& file) const;
    std::filesystem::path AssetPath(const Resource& asset) const;

    bool ReadMeta(const std::filesystem::path& assetFile, Resource& asset);
    void WriteMeta(const Resource& asset) const;
    void RemoveRecords(Uid assetUid, bool deleteAssetFiles);
    void RemoveMeshResource(Uid meshUid);
    void RemoveStaleAssets();

    std::filesystem::path m_assetsRoot;
    std::filesystem::path m_libraryRoot;
    std::map<Uid, Resource> m_resources;
    std::map<std::string, Uid> m_assetByPath;
};
}
