find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)
find_package(DevIL REQUIRED)

add_library(Engine STATIC
    src/Application.cpp
    src/CameraController.cpp
    src/ComponentCamera.cpp
    src/ComponentMesh.cpp
    src/ComponentTexture.cpp
    src/ComponentTransform.cpp
    src/DebugDraw.cpp
    src/Frustum.cpp
    src/GameObject.cpp
    src/ImageData.cpp
    src/Json.cpp
    src/Log.cpp
    src/Mesh.cpp
    src/MeshData.cpp
    src/ModelImporter.cpp
    src/Octree.cpp
    src/Picking.cpp
    src/Primitives.cpp
    src/Ray.cpp
    src/Renderer.cpp
    src/ResourceManager.cpp
    src/ResourceStats.cpp
    src/Scene.cpp
    src/SceneSerializer.cpp
    src/SystemInfo.cpp
    src/Texture.cpp
    src/Uid.cpp
)
target_include_directories(Engine PUBLIC include)
target_link_libraries(Engine
    PUBLIC  SDL3::SDL3 glad::glad glm::glm
    PRIVATE assimp::assimp ${IL_LIBRARIES} ${ILU_LIBRARIES} ${ILUT_LIBRARIES}
)
target_include_directories(Engine PRIVATE ${IL_INCLUDE_DIR})

if(WIN32)
    target_link_libraries(Engine PRIVATE psapi advapi32)
endif()
