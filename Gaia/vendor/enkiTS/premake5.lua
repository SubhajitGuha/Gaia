IncludeDir["TaskScheduler"] = "Gaia/vendor/enkiTS"

project "enkiTS"
	kind "StaticLib"
	language "c++"
	staticruntime "off"
    cppdialect "c++20"

	targetdir ("bin/" .. outputdir .. "/%{prj.name}")
	objdir ("bin-int/" .. outputdir .. "/%{prj.name}")

	files
	{
		"TaskScheduler.h",
		"LockLessMultiReadPipe.h",
		"TaskScheduler.cpp",
	}

	filter "configurations:Debug"
		runtime "Debug"
		symbols "on"

	filter "configurations:Release"
		runtime "Release"
		optimize "on"

	filter "configurations:Dist"
		runtime "Release"
		optimize "on"
        symbols "off"