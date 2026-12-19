#pragma once

#include "Engine/MeshData.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <string>
#include <vector>

namespace Engine
{
struct ImportedNode
{
    std::string name;
    int parent = -1;
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
    int meshIndex = -1;
};

struct ImportedModel
{
    std::string name;
    std::vector<MeshData> meshes;
    std::vector<std::string> meshTextureFiles;
    std::vector<glm::vec4> meshColors;
    std::vector<ImportedNode> nodes;
};
}
