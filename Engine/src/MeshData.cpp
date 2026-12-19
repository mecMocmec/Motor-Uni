#include "Engine/MeshData.h"

#include <cstdint>
#include <fstream>

namespace Engine
{
namespace
{
constexpr std::uint32_t kMagic = 0x4853454D;
constexpr std::uint32_t kVersion = 1;
constexpr std::uint32_t kMaxElements = 100000000;

template <class T>
void Write(std::ostream& os, const T& value)
{
    os.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <class T>
T Read(std::istream& is)
{
    T value{};
    is.read(reinterpret_cast<char*>(&value), sizeof(T));
    return value;
}
}

std::ostream& operator<<(std::ostream& os, const MeshData& mesh)
{
    Write<std::uint32_t>(os, kMagic);
    Write<std::uint32_t>(os, kVersion);
    Write<std::uint32_t>(os, static_cast<std::uint32_t>(mesh.vertices.size()));
    Write<std::uint32_t>(os, static_cast<std::uint32_t>(mesh.indices.size()));
    Write<std::uint32_t>(os, static_cast<std::uint32_t>(mesh.name.size()));
    Write(os, mesh.aabbMin);
    Write(os, mesh.aabbMax);
    os.write(mesh.name.data(), static_cast<std::streamsize>(mesh.name.size()));
    os.write(reinterpret_cast<const char*>(mesh.vertices.data()), static_cast<std::streamsize>(mesh.vertices.size() * sizeof(Vertex)));
    os.write(reinterpret_cast<const char*>(mesh.indices.data()), static_cast<std::streamsize>(mesh.indices.size() * sizeof(std::uint32_t)));
    return os;
}

std::istream& operator>>(std::istream& is, MeshData& mesh)
{
    if (Read<std::uint32_t>(is) != kMagic || Read<std::uint32_t>(is) != kVersion)
    {
        is.setstate(std::ios::failbit);
        return is;
    }
    const std::uint32_t vertexCount = Read<std::uint32_t>(is);
    const std::uint32_t indexCount = Read<std::uint32_t>(is);
    const std::uint32_t nameLength = Read<std::uint32_t>(is);
    if (!is || vertexCount > kMaxElements || indexCount > kMaxElements || nameLength > 4096)
    {
        is.setstate(std::ios::failbit);
        return is;
    }
    mesh.aabbMin = Read<glm::vec3>(is);
    mesh.aabbMax = Read<glm::vec3>(is);
    mesh.name.resize(nameLength);
    is.read(mesh.name.data(), static_cast<std::streamsize>(nameLength));
    mesh.vertices.resize(vertexCount);
    is.read(reinterpret_cast<char*>(mesh.vertices.data()), static_cast<std::streamsize>(vertexCount * sizeof(Vertex)));
    mesh.indices.resize(indexCount);
    is.read(reinterpret_cast<char*>(mesh.indices.data()), static_cast<std::streamsize>(indexCount * sizeof(std::uint32_t)));
    return is;
}

bool SaveMeshFile(const std::filesystem::path& path, const MeshData& mesh)
{
    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    file << mesh;
    return static_cast<bool>(file);
}

bool LoadMeshFile(const std::filesystem::path& path, MeshData& mesh)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    file >> mesh;
    return static_cast<bool>(file);
}
}
