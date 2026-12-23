# Summary 

This is a simple vulkan setup to render a GLSL shader. It uses my NVIDIA GPU. If you have another GPU it might need some updates or a different OS. But this is as simple as it 
gets for shaders I think.

# apptwo

A small Vulkan app in C++ that runs a GLSL window shader and reloads it when you save.

## What it does

- Opens a window with SDL3
- Draws one full-screen triangle, with no vertex buffer
- Recompiles `shader.vert` and `shader.frag` when you save them, while the app is running
- Keeps the last working shader on screen if there is a typo, and prints the error
- Uses Vulkan dynamic rendering and synchronization2

## What you need

- Windows with a discrete GPU (tested on an NVIDIA RTX 4060 Laptop)
- [Vulkan SDK](https://vulkan.lunarg.com/)
- Visual Studio with "Desktop development with C++"

SDL3 is taken from the Vulkan SDK if it is there. If not, CMake downloads it.

## Run it

1. Clone this repo.
2. In Visual Studio, choose **File > Open > Folder** and pick the repo folder.
3. Wait for CMake to finish.
4. Pick `apptwo.exe` next to the green play button and press **Ctrl+F5**.

## Edit the shader

Leave the app open, edit `apptwo/shader.frag`, and save. The window updates by itself.

## Files

| File | What it is |
|---|---|
| `apptwo/apptwo.cpp` | All the Vulkan code |
| `apptwo/shader.vert` | Makes the full-screen triangle |
| `apptwo/shader.frag` | The shader you see on screen |
| `apptwo/CMakeLists.txt` | Finds Vulkan and SDL3, builds the app |
