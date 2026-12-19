#include "Engine/SceneSerializer.h"

#include "Engine/ComponentCamera.h"
#include "Engine/ComponentMesh.h"
#include "Engine/ComponentTexture.h"
#include "Engine/ComponentTransform.h"
#include "Engine/Log.h"
#include "Engine/Primitives.h"
#include "Engine/ResourceManager.h"
#include "Engine/Scene.h"
#include "PathUtil.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace Engine::SceneSerializer
{
namespace
{
Json Vec3ToJson(const glm::vec3& value)
{
    Json json = Json::MakeArray();
    json.Push(value.x);
    json.Push(value.y);
    json.Push(value.z);
    return json;
}

glm::vec3 JsonToVec3(const Json& json, const glm::vec3& fallback)
{
    if (json.Size() < 3)
    {
        return fallback;
    }
    return glm::vec3(json.Item(0).AsFloat(), json.Item(1).AsFloat(), json.Item(2).AsFloat());
}

void SerializeGameObject(const GameObject& gameObject, Uid parentUid, Json& list)
{
    Json entry = Json::MakeObject();
    entry.Set("UID", gameObject.GetUid());
    entry.Set("ParentUID", parentUid);
    entry.Set("Name", gameObject.GetName());
    entry.Set("Active", gameObject.IsActive());
    entry.Set("Static", gameObject.IsStatic());

    const ComponentTransform& transform = gameObject.GetTransform();
    entry.Set("Translation", Vec3ToJson(transform.GetPosition()));
    Json rotation = Json::MakeArray();
    rotation.Push(transform.GetRotation().x);
    rotation.Push(transform.GetRotation().y);
    rotation.Push(transform.GetRotation().z);
    rotation.Push(transform.GetRotation().w);
    entry.Set("Rotation", std::move(rotation));
    entry.Set("Scale", Vec3ToJson(transform.GetScale()));

    if (gameObject.HasAabb())
    {
        entry.Set("AabbMin", Vec3ToJson(gameObject.GetWorldAabb().min));
        entry.Set("AabbMax", Vec3ToJson(gameObject.GetWorldAabb().max));
    }

    Json components = Json::MakeArray();
    if (const ComponentMesh* mesh = gameObject.GetComponent<ComponentMesh>())
    {
        Json component = Json::MakeObject();
        component.Set("Type", "Mesh");
        component.Set("Active", mesh->IsActive());
        component.Set("Mesh", mesh->GetMeshUid());
        component.Set("Primitive", mesh->GetPrimitive());
        component.Set("ShowTriangleNormals", mesh->ShowTriangleNormals());
        component.Set("ShowVertexNormals", mesh->ShowVertexNormals());
        if (mesh->HasColor())
        {
            component.Set("Color", Vec3ToJson(mesh->GetColor()));
        }
        components.Push(std::move(component));
    }
    if (const ComponentTexture* texture = gameObject.GetComponent<ComponentTexture>())
    {
        Json component = Json::MakeObject();
        component.Set("Type", "Texture");
        component.Set("Active", texture->IsActive());
        component.Set("Texture", texture->GetTextureUid());
        component.Set("Checkers", texture->UseCheckers());
        components.Push(std::move(component));
    }
    if (const ComponentCamera* camera = gameObject.GetComponent<ComponentCamera>())
    {
        Json component = Json::MakeObject();
        component.Set("Type", "Camera");
        component.Set("Active", camera->IsActive());
        component.Set("Fov", camera->GetFovDegrees());
        component.Set("Near", camera->GetNearPlane());
        component.Set("Far", camera->GetFarPlane());
        components.Push(std::move(component));
    }
    entry.Set("Components", std::move(components));
    list.Push(std::move(entry));

    for (const auto& child : gameObject.GetChildren())
    {
        SerializeGameObject(*child, gameObject.GetUid(), list);
    }
}

void DeserializeComponent(const Json& component, GameObject& gameObject)
{
    const std::string& type = component.At("Type").AsString();
    const bool active = component.At("Active").AsBool(true);
    ResourceManager* resources = ResourceManager::Instance();

    if (type == "Mesh")
    {
        const Uid meshUid = component.At("Mesh").AsUint();
        const std::string& primitive = component.At("Primitive").AsString();

        std::shared_ptr<Mesh> mesh;
        if (meshUid != 0 && resources != nullptr)
        {
            mesh = resources->AcquireMesh(meshUid);
        }
        else if (!primitive.empty())
        {
            mesh = Primitives::CreateByName(primitive);
        }
        if (mesh == nullptr)
        {
            ENGINE_LOGF("Mesh of '{}' could not be restored", gameObject.GetName());
            return;
        }
        ComponentMesh& meshComponent = gameObject.AddComponent<ComponentMesh>(mesh, meshUid, primitive);
        meshComponent.SetActive(active);
        meshComponent.SetShowTriangleNormals(component.At("ShowTriangleNormals").AsBool(false));
        meshComponent.SetShowVertexNormals(component.At("ShowVertexNormals").AsBool(false));
        const Json& color = component.At("Color");
        if (color.Size() >= 3)
        {
            meshComponent.SetColor(glm::vec3(color.Item(0).AsFloat(), color.Item(1).AsFloat(), color.Item(2).AsFloat()));
        }
    }
    else if (type == "Texture")
    {
        const Uid textureUid = component.At("Texture").AsUint();
        std::shared_ptr<Texture> texture;
        if (textureUid != 0 && resources != nullptr)
        {
            texture = resources->AcquireTexture(textureUid);
        }
        ComponentTexture& textureComponent = gameObject.AddComponent<ComponentTexture>(texture, texture != nullptr ? textureUid : 0);
        textureComponent.SetActive(active);
        textureComponent.SetUseCheckers(component.At("Checkers").AsBool(false));
    }
    else if (type == "Camera")
    {
        ComponentCamera& camera = gameObject.AddComponent<ComponentCamera>();
        camera.SetActive(active);
        camera.SetFovDegrees(component.At("Fov").AsFloat(60.0f));
        camera.SetClipPlanes(component.At("Near").AsFloat(0.1f), component.At("Far").AsFloat(1000.0f));
    }
}
}

Json Serialize(const Scene& scene)
{
    Json list = Json::MakeArray();
    for (const auto& child : scene.GetRoot().GetChildren())
    {
        SerializeGameObject(*child, 0, list);
    }
    Json root = Json::MakeObject();
    root.Set("Version", 1);
    root.Set("GameObjects", std::move(list));
    return root;
}

bool Deserialize(const Json& json, Scene& scene)
{
    const Json& list = json.At("GameObjects");
    if (!list.IsArray())
    {
        ENGINE_LOG("Scene file has no GameObjects list");
        return false;
    }

    scene.Clear();
    std::map<Uid, GameObject*> byUid;
    for (std::size_t i = 0; i < list.Size(); ++i)
    {
        const Json& entry = list.Item(i);

        GameObject* parent = &scene.GetRoot();
        const auto found = byUid.find(entry.At("ParentUID").AsUint());
        if (found != byUid.end())
        {
            parent = found->second;
        }

        GameObject& gameObject = parent->CreateChild(entry.At("Name").AsString());
        gameObject.SetUid(entry.At("UID").AsUint(gameObject.GetUid()));
        gameObject.SetActive(entry.At("Active").AsBool(true));
        gameObject.SetStatic(entry.At("Static").AsBool(false));
        byUid[gameObject.GetUid()] = &gameObject;

        ComponentTransform& transform = gameObject.GetTransform();
        transform.SetPosition(JsonToVec3(entry.At("Translation"), glm::vec3(0.0f)));
        transform.SetScale(JsonToVec3(entry.At("Scale"), glm::vec3(1.0f)));
        const Json& rotation = entry.At("Rotation");
        if (rotation.Size() >= 4)
        {
            transform.SetRotation(glm::quat(rotation.Item(3).AsFloat(1.0f), rotation.Item(0).AsFloat(), rotation.Item(1).AsFloat(), rotation.Item(2).AsFloat()));
        }

        const Json& components = entry.At("Components");
        for (std::size_t c = 0; c < components.Size(); ++c)
        {
            DeserializeComponent(components.Item(c), gameObject);
        }
    }

    scene.MarkOctreeDirty();
    scene.Update();
    return true;
}

std::string SaveToString(const Scene& scene)
{
    return Serialize(scene).Dump();
}

bool LoadFromString(Scene& scene, const std::string& text)
{
    Json json;
    std::string error;
    if (!Json::Parse(text, json, error))
    {
        ENGINE_LOGF("Invalid scene data: {}", error);
        return false;
    }
    return Deserialize(json, scene);
}

bool SaveToFile(const Scene& scene, const std::string& utf8Path)
{
    const std::filesystem::path path = FromUtf8(utf8Path);
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);

    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        ENGINE_LOGF("Could not write the scene file '{}'", utf8Path);
        return false;
    }
    file << SaveToString(scene);
    ENGINE_LOGF("Scene saved to '{}'", utf8Path);
    return static_cast<bool>(file);
}

bool LoadFromFile(Scene& scene, const std::string& utf8Path)
{
    std::ifstream file(FromUtf8(utf8Path), std::ios::binary);
    if (!file)
    {
        ENGINE_LOGF("Could not open the scene file '{}'", utf8Path);
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    const bool ok = LoadFromString(scene, buffer.str());
    if (ok)
    {
        ENGINE_LOGF("Scene loaded from '{}'", utf8Path);
    }
    return ok;
}
}
