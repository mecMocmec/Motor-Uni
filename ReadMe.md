# Motor

This project is a simple game engine made in C++ for the Game Engines subject at CITM (UPC).

Repository: https://github.com/mecMocmec/Motor-Uni

## Made by

- Elena Ibañez Armora: https://github.com/mecMocmec
- Marcel Pascual Martinez: https://github.com/guifre1714
- Marc Port Prat: https://github.com/Marcoto06

## How to run

Unzip the release and run `Editor.exe`. Keep the `Assets` folder next to the executable. The `Library` folder is generated automatically from `Assets` the first time the editor starts, so it can be deleted at any time. The Street scene is loaded by default.

## Controls

- Hold the **right mouse button** to look around and move with **W A S D**. Use **Q** and **E** to lower and raise the camera. **Shift** doubles the speed.
- While holding the right mouse button, the **mouse wheel** increases or decreases the camera speed. If you don't hold it, the wheel zooms in and out.
- **Alt + left mouse button** orbits around the selected GameObject, **middle mouse button** pans, and **Alt + right mouse button** moves the camera forward and backward.
- **F** focuses the camera on the selected GameObject.
- **Left click** in the Scene window selects the GameObject under the mouse.
- **Drag & drop** an FBX or a texture into the Scene window to load it.

## Editor windows

- **Hierarchy**: shows all the GameObjects. Drag one onto another to change its parent (its position in the world is kept). Right click to create or delete GameObjects.
- **Inspector**: shows the components of the selected GameObject and lets you modify them. Meshes and textures can be changed by dragging them from the Assets window.
- **GameObject menu**: create empty GameObjects, primitive shapes (cube, sphere, pyramid, cylinder) and cameras.
- **View menu**: choose which windows are open: Scene, Hierarchy, Inspector, Assets, Playback, Console, Configuration and About.
- **Help menu**: GitHub documentation (we didn't know how to implement it, so it opens a page that does not exist), report a bug, download the latest release and the About window.
- **About**: information about the program, the licence, the group members and a link to the GitHub page.
- **Console**: the program prints different information here while it runs.
- **Configuration**: change things like fullscreen, how textures are loaded and more, see information about your device and check how the program is running.

## Things added in this release

- Camera component with frustum culling. The Configuration window shows how many meshes are drawn and culled.
- AABB for every GameObject and highlight of the selected one.
- Custom file formats in `Library` (`.mesh`, `.tex`, `.model`), generated from the original files in `Assets`. Import settings are stored in `.meta` files.
- Resource management with reference counting.
- Every GameObject and resource has a unique ID. Scenes are saved and loaded as JSON files (File menu).
- Mouse picking and an octree for GameObjects marked as Static.

- **Assets**: all the assets inside the project. Select one to see its details and import options, and reimport it if you made changes (we had to do this ourselves when loading the textures of the Street model).
- **Playback**: Play, Pause, Stop and Step. Stop restores the scene as it was before pressing Play.

There are no extra functionalities.

## Additional comments and instructions

- The different windows initially appear small and you may need to resize them yourself.
- Three meshes of the Street model (the ground among them) have no texture in the FBX, so they are drawn with the material colour.
- We had trouble compiling in Release due to CMake errors and consulted Claude AI to help us compile it (we used the terminal). During the development of the project, this same tool was used when we faced bugs, errors or things that didn't work as intended and we didn't know why.