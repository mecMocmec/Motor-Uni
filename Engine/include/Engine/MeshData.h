#pragma once

#include "Engine/Mesh.h"

#include <filesystem>
#include <iosfwd>
#include <string>
#include <vector>

namespace Engine
{
struct MeshData
{
    std::string name;
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    glm::vec3 aabbMin{0.0f};
    glm::vec3 aabbMax{0.0f};
};

std::ostream& operator<<(std::ostream& os, const MeshData& mesh);
std::istream& operator>>(std::istream& is, MeshData& mesh);

bool SaveMeshFile(const std::filesystem::path& path, const MeshData& mesh);
bool LoadMeshFile(const std::filesystem::path& path, MeshData& mesh);
}
