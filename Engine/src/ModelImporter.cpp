#include "Engine/ModelImporter.h"

#include "Engine/Log.h"
#include "PathUtil.h"

#include <assimp/cimport.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>
#include <unordered_set>
#include <vector>

namespace Engine::ModelImporter
{
namespace
{
namespace fs = std::filesystem;

aiLogStream g_logStream{};
bool g_logAttached = false;
std::string g_resourcesRoot;

void AssimpLogCallback(const char* message, char* )
{
    std::string text(message);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
    {
        text.pop_back();
    }
    ENGINE_LOGF("[Assimp] {}", text);
}

std::string ToLowerAscii(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool IsTriangleMesh(const aiMesh& mesh)
{
    return (mesh.mPrimitiveTypes & aiPrimitiveType_TRIANGLE) != 0 && mesh.mNumFaces > 0;
}

fs::path SearchByName(const fs::path& root, const std::string& lowerFileName)
{
    std::error_code error;
    if (root.empty() || !fs::is_directory(root, error))
    {
        return {};
    }
    for (const auto& entry : fs::recursive_directory_iterator(root, error))
    {
        if (entry.is_regular_file(error) && ToLowerAscii(ToUtf8(entry.path().filename())) == lowerFileName)
        {
            return entry.path();
        }
    }
    return {};
}

fs::path FindTextureFile(const std::string& referenced, const fs::path& modelDirectory)
{
    const std::size_t separator = referenced.find_last_of("/\\");
    const std::string fileName = separator == std::string::npos ? referenced : referenced.substr(separator + 1);
    if (fileName.empty())
    {
        return {};
    }

    std::error_code error;
    const fs::path next(modelDirectory / FromUtf8(fileName));
    if (fs::is_regular_file(next, error))
    {
        return next;
    }
    const fs::path asGiven = FromUtf8(referenced);
    if (fs::is_regular_file(asGiven, error))
    {
        return asGiven;
    }

    const std::string lowerName = ToLowerAscii(fileName);
    fs::path found = SearchByName(modelDirectory, lowerName);
    if (found.empty())
    {
        found = SearchByName(FromUtf8(g_resourcesRoot), lowerName);
    }
    return found;
}

std::string ResolveTexture(const aiScene& scene, const aiMesh& mesh, const fs::path& modelDirectory)
{
    if (mesh.mMaterialIndex >= scene.mNumMaterials)
    {
        return {};
    }
    const aiMaterial* material = scene.mMaterials[mesh.mMaterialIndex];
    const aiTextureType candidates[] = {aiTextureType_DIFFUSE, aiTextureType_BASE_COLOR, aiTextureType_UNKNOWN};
    aiString path;
    bool foundSlot = false;
    for (const aiTextureType type : candidates)
    {
        if (aiGetMaterialTextureCount(material, type) > 0 &&
            aiGetMaterialTexture(material, type, 0, &path, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == aiReturn_SUCCESS)
        {
            foundSlot = true;
            break;
        }
    }
    if (!foundSlot)
    {
        ENGINE_LOGF("Material {} of the model has no diffuse texture", mesh.mMaterialIndex);
        return {};
    }

    const std::string referenced = path.C_Str();
    if (referenced.empty() || referenced.front() == '*')
    {
        return {};
    }
    const fs::path file = FindTextureFile(referenced, modelDirectory);
    if (file.empty())
    {
        ENGINE_LOGF("Texture '{}' referenced by the model was not found", referenced);
        return {};
    }
    return ToUtf8(file);
}

glm::vec4 ResolveColor(const aiScene& scene, const aiMesh& mesh)
{
    if (mesh.mMaterialIndex >= scene.mNumMaterials)
    {
        return glm::vec4(0.0f);
    }
    aiColor3D color(0.8f, 0.8f, 0.8f);
    if (scene.mMaterials[mesh.mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE, color) != aiReturn_SUCCESS)
    {
        return glm::vec4(0.0f);
    }
    return glm::vec4(color.r, color.g, color.b, 1.0f);
}

MeshData ConvertMesh(const aiMesh& source, float scale)
{
    MeshData data;
    data.name = source.mName.length > 0 ? source.mName.C_Str() : "Mesh";

    const bool hasNormals = source.HasNormals();
    const bool hasUvs = source.HasTextureCoords(0);

    data.vertices.reserve(source.mNumVertices);
    for (unsigned int i = 0; i < source.mNumVertices; ++i)
    {
        Vertex vertex{};
        vertex.position = glm::vec3(source.mVertices[i].x, source.mVertices[i].y, source.mVertices[i].z) * scale;
        vertex.normal = hasNormals ? glm::vec3(source.mNormals[i].x, source.mNormals[i].y, source.mNormals[i].z) : glm::vec3(0.0f, 1.0f, 0.0f);
        vertex.uv = hasUvs ? glm::vec2(source.mTextureCoords[0][i].x, source.mTextureCoords[0][i].y) : glm::vec2(0.0f);
        data.vertices.push_back(vertex);
    }

    data.indices.reserve(static_cast<std::size_t>(source.mNumFaces) * 3);
    for (unsigned int i = 0; i < source.mNumFaces; ++i)
    {
        const aiFace& face = source.mFaces[i];
        if (face.mNumIndices == 3)
        {
            data.indices.insert(data.indices.end(), {face.mIndices[0], face.mIndices[1], face.mIndices[2]});
        }
    }

    if (!data.vertices.empty())
    {
        data.aabbMin = data.vertices.front().position;
        data.aabbMax = data.vertices.front().position;
        for (const Vertex& vertex : data.vertices)
        {
            data.aabbMin = glm::min(data.aabbMin, vertex.position);
            data.aabbMax = glm::max(data.aabbMax, vertex.position);
        }
    }
    return data;
}

void ImportNode(const aiNode& node, int parent, const ImportSettings& settings, const std::vector<int>& meshMap,
                const std::unordered_set<std::string>& ignored, ImportedModel& out)
{
    if (parent >= 0 && ignored.count(node.mName.C_Str()) > 0)
    {
        return;
    }

    aiVector3D scaling;
    aiQuaternion rotation;
    aiVector3D position;
    node.mTransformation.Decompose(scaling, rotation, position);

    ImportedNode imported;
    imported.name = node.mName.length > 0 ? node.mName.C_Str() : "Node";
    imported.parent = parent;
    imported.position = glm::vec3(position.x, position.y, position.z) * settings.globalScale;
    imported.rotation = glm::quat(rotation.w, rotation.x, rotation.y, rotation.z);
    imported.scale = glm::vec3(scaling.x, scaling.y, scaling.z);

    std::vector<int> meshIndices;
    for (unsigned int i = 0; i < node.mNumMeshes; ++i)
    {
        const int mapped = meshMap[node.mMeshes[i]];
        if (mapped >= 0)
        {
            meshIndices.push_back(mapped);
        }
    }
    if (meshIndices.size() == 1)
    {
        imported.meshIndex = meshIndices.front();
    }

    const int index = static_cast<int>(out.nodes.size());
    out.nodes.push_back(imported);

    if (meshIndices.size() > 1)
    {
        for (const int meshIndex : meshIndices)
        {
            ImportedNode child;
            child.name = out.meshes[static_cast<std::size_t>(meshIndex)].name;
            child.parent = index;
            child.meshIndex = meshIndex;
            out.nodes.push_back(child);
        }
    }

    for (unsigned int i = 0; i < node.mNumChildren; ++i)
    {
        ImportNode(*node.mChildren[i], index, settings, meshMap, ignored, out);
    }
}
}

void Init()
{
    if (g_logAttached)
    {
        return;
    }
    g_logStream.callback = AssimpLogCallback;
    g_logStream.user = nullptr;
    aiAttachLogStream(&g_logStream);
    g_logAttached = true;
    ENGINE_LOG("Assimp log stream attached");
}

void Shutdown()
{
    if (g_logAttached)
    {
        aiDetachAllLogStreams();
        g_logAttached = false;
    }
}

void SetResourcesRoot(const std::string& utf8Path)
{
    g_resourcesRoot = utf8Path;
}

bool Import(const std::string& utf8Path, const ImportSettings& settings, ImportedModel& out)
{
    ENGINE_LOGF("Importing '{}'", utf8Path);

    const unsigned int flags = aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices | aiProcess_SortByPType;
    const aiScene* scene = aiImportFile(utf8Path.c_str(), flags);
    if (scene == nullptr || scene->mRootNode == nullptr || !scene->HasMeshes())
    {
        ENGINE_LOGF("Error loading '{}': {}", utf8Path, aiGetErrorString());
        if (scene != nullptr)
        {
            aiReleaseImport(scene);
        }
        return false;
    }

    out = ImportedModel{};
    out.name = ToUtf8(FromUtf8(utf8Path).stem());
    const fs::path modelDirectory = FromUtf8(utf8Path).parent_path();

    std::vector<int> meshMap(scene->mNumMeshes, -1);
    for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
    {
        const aiMesh& source = *scene->mMeshes[i];
        if (!IsTriangleMesh(source))
        {
            continue;
        }
        meshMap[i] = static_cast<int>(out.meshes.size());
        out.meshes.push_back(ConvertMesh(source, settings.globalScale));
        out.meshTextureFiles.push_back(ResolveTexture(*scene, source, modelDirectory));
        out.meshColors.push_back(out.meshTextureFiles.back().empty() ? ResolveColor(*scene, source) : glm::vec4(0.0f));
    }

    std::unordered_set<std::string> ignored;
    if (settings.ignoreCamerasAndLights)
    {
        for (unsigned int i = 0; i < scene->mNumCameras; ++i)
        {
            ignored.insert(scene->mCameras[i]->mName.C_Str());
        }
        for (unsigned int i = 0; i < scene->mNumLights; ++i)
        {
            ignored.insert(scene->mLights[i]->mName.C_Str());
        }
    }

    ImportNode(*scene->mRootNode, -1, settings, meshMap, ignored, out);
    aiReleaseImport(scene);

    if (out.nodes.empty())
    {
        return false;
    }

    if (settings.zUpToYUp)
    {
        const glm::quat fix = glm::angleAxis(glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        ImportedNode& root = out.nodes.front();
        root.rotation = fix * root.rotation;
        root.position = fix * root.position;
    }
    out.nodes.front().name = out.name;

    ENGINE_LOGF("Model '{}' parsed: {} nodes, {} meshes", out.name, out.nodes.size(), out.meshes.size());
    return true;
}
}
