#pragma once

#include "Engine/Json.h"

#include <string>

namespace Engine
{
class Scene;

namespace SceneSerializer
{
Json Serialize(const Scene& scene);
bool Deserialize(const Json& json, Scene& scene);

std::string SaveToString(const Scene& scene);
bool LoadFromString(Scene& scene, const std::string& text);

bool SaveToFile(const Scene& scene, const std::string& utf8Path);
bool LoadFromFile(Scene& scene, const std::string& utf8Path);
}
}
