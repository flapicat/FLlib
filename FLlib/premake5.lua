if outputdir == nil then
	outputdir = "%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}"
end

FLlibIncludeDir = {}
FLlibIncludeDir["FLlib"] = path.getabsolute(_SCRIPT_DIR .. "/src")
FLlibIncludeDir["spdlog"] = path.getabsolute(_SCRIPT_DIR .. "/vendor/spdlog/include")
FLlibIncludeDir["GLFW"] = path.getabsolute(_SCRIPT_DIR .. "/vendor/GLFW/include")
FLlibIncludeDir["glad"] = path.getabsolute(_SCRIPT_DIR .. "/vendor/glad/include")
FLlibIncludeDir["glm"] = path.getabsolute(_SCRIPT_DIR .. "/vendor/glm")

group "Dependencies"
	include "vendor/GLFW"
	include "vendor/glad"
group ""

project "FLlib"
	kind "StaticLib"
	language "C++"
	cppdialect "C++23"
	staticruntime "on"
	buildoptions "/utf-8"

	targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

	files
	{
		"src/**.h",
		"src/**.cpp"
	}

	includedirs
	{
		"%{FLlibIncludeDir.FLlib}",
		"%{FLlibIncludeDir.spdlog}",
		"%{FLlibIncludeDir.GLFW}",
		"%{FLlibIncludeDir.glad}",
		"%{FLlibIncludeDir.glm}",
	}

	links
	{
		"GLFW",
		"glad",
		"opengl32.lib"
	}

	filter "system:windows"
		systemversion "latest"

	filter "configurations:Debug"
		defines "DEBUG"
		runtime "Debug"
		symbols "on"

	filter "configurations:Release"
		defines { "RELEASE", "NDEBUG" }
		runtime "Release"
		optimize "on"

	filter {}
