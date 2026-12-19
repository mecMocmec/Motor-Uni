find_package(imgui CONFIG REQUIRED)

add_executable(Editor
    src/AboutWindow.cpp
    src/AssetsPanel.cpp
    src/CameraInputHandler.cpp
    src/ConfigurationPanel.cpp
    src/EditorUI.cpp
    src/main.cpp
    src/ProjectInfo.cpp
)
target_link_libraries(Editor PRIVATE Engine imgui::imgui)

add_custom_target(CopyAssets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/Assets $<TARGET_FILE_DIR:Editor>/Assets
)
add_dependencies(Editor CopyAssets)
