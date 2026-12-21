# FLlib

A small C++ library for making 3D apps with OpenGL. It opens a window, handles input and draws lit 3D shapes with a few lines of code.

## Features

- Window, event queue and keyboard / mouse input
- Perspective camera with a ready-made fly camera controller
- Batch renderer for lines, spheres, boxes and your own meshes
- Position / rotation / scale through `Transform` or any `glm::mat4`
- Lighting: ambient, up to 4 directional lights and up to 16 point lights, with specular highlights
- Logging with `LOG_INFO`, `LOG_WARN`, ... using `std::format` syntax

## Requirements

- Windows, x64
- Visual Studio 2022 (C++23)

All libraries FLlib uses are already in the repository, so nothing else has to be installed.

## Building the repository

```
git clone https://github.com/flapicat/FLlib
cd FLlib
generate-sln22.bat
```

Open `FLlib.sln` and build. `Sandbox` is the example project and starts by default.

Sandbox controls: `WASD` move, `Q` / `E` down / up, hold right mouse button to look around, scroll to zoom, `1` / `2` / `3` toggle lights, `SPACE` pause, `ESC` quit.

## Using FLlib in your own project

FLlib uses [premake](https://premake.github.io/). Your project needs a premake setup too.

**1. Put FLlib into your project**, for example in `vendor/FLlib`:

```
git submodule add https://github.com/flapicat/FLlib vendor/FLlib
```

(or just `git clone` it there)

**2. Include it in your `premake5.lua`** and link it:

```lua
workspace "MyApp"
	architecture "x64"
	startproject "MyApp"

	configurations
	{
		"Debug",
		"Release"
	}

include "vendor/FLlib/FLlib"

project "MyApp"
	kind "ConsoleApp"
	language "C++"
	cppdialect "C++23"
	staticruntime "on"

	files
	{
		"src/**.h",
		"src/**.cpp"
	}

	includedirs
	{
		"%{FLlibIncludeDir.FLlib}",
		"%{FLlibIncludeDir.glm}",
	}

	links
	{
		"FLlib"
	}

	filter "configurations:Debug"
		runtime "Debug"
		symbols "on"

	filter "configurations:Release"
		runtime "Release"
		optimize "on"
```

`cppdialect "C++23"` and `staticruntime "on"` are required, without them your project won't compile or link with FLlib.

**3. Generate the solution** with premake (FLlib has one in `vendor/FLlib/vendor/premake`):

```
vendor\FLlib\vendor\premake\premake5.exe vs2022
```

GLFW and Glad show up in the solution under `Dependencies`. They are built together with FLlib, you don't have to do anything with them.

## Example

```cpp
#include "FLlib.h"
#include "PerspectiveCameraController.h"

int main() {
	FLlib::Log::init();
	auto window = FLlib::Window::Create({ 1280, 720, "My App" });
	FLlib::Renderer::Init();
	FLlib::Globals::EnableLighting = true;

	auto& camera = FLlib::Globals::Camera;
	camera.SetPosition({ 0.0f, 2.0f, 6.0f });
	camera.SetRotation(-15.0f, -90.0f);
	camera.Controller = FLlib::CameraController; // WASD + Q/E to move, hold right mouse to look

	FLlib::DirectionalLight sun;
	sun.Direction = { -0.5f, -1.0f, -0.3f };

	while (FLlib::Globals::AppShouldRun) {
		FLlib::Globals::timeStep.Update();
		if (FLlib::Input::OnKeyPressed(FLlib::Key::ESCAPE))
			FLlib::Globals::AppShouldRun = false;

		camera.OnUpdate();

		FLlib::Renderer::BeginRender();
		FLlib::Renderer::AddDirectionalLight(sun); // lights are cleared every frame, add them before drawing

		FLlib::Renderer::RenderRect({ 0.0f, -0.1f, 0.0f }, { 10.0f, 0.2f, 10.0f });
		FLlib::Renderer::RenderSphere({ 0.0f, 1.0f, 0.0f }, 1.0f, FLlib::Color::Red);

		FLlib::Renderer::EndRender();
		FLlib::Globals::Window->OnUpdate();
	}
}
```

For a bigger example with point lights and transforms see [`Sandbox/src/main.cpp`](Sandbox/src/main.cpp).

## Project structure

```
FLlib/
├── FLlib/
│   ├── src/            the library
│   ├── vendor/         libraries used by FLlib (GLFW, Glad, glm, spdlog)
│   └── premake5.lua    the FLlib project
├── Sandbox/            example project
├── vendor/premake/     premake, used to generate the solution
└── premake5.lua        workspace for FLlib + Sandbox
```

## Libraries used

- [GLFW](https://www.glfw.org/) - window and input
- [Glad](https://github.com/Dav1dde/glad) - OpenGL loader
- [glm](https://github.com/g-truc/glm) - math (`glm::vec3`, `glm::mat4`, ...), also used in FLlib's API
- [spdlog](https://github.com/gabime/spdlog) - logging

Each one keeps its own license in its folder in `FLlib/vendor`.

## License

FLlib is licensed under the MIT License, see [LICENSE](LICENSE).
