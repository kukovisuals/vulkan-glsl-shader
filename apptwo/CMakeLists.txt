# CMakeList.txt : CMake project for apptwo, include source and define
# project specific logic here.
#

# Add source to this project's executable.
add_executable (apptwo "apptwo.cpp" "apptwo.h" )

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET apptwo PROPERTY CXX_STANDARD 20)
endif()

# 1 ----------------------------
# find the vulkan sdk
find_package(Vulkan REQUIRED)
#let the app use vulkan
# target_link_libraries("apptwo" PRIVATE Vulkan::Vulkan)

# 2 ----------------------------//

list(APPEND CMAKE_PREFIX_PATH "$ENV{VULKAN_SDK}")

# USE SDL3 from the SDK
find_package(SDL3 CONFIG PATHS "$ENV{VULKAN_SDK}" NO_DEFAULT_PATH)

message(STATUS "SDL3 from: ${SDL3_DIR}")

if(NOT SDL3_FOUND)
	if(EXISTS "C:/libs/SDL/CMakeLists.txt")
		message(STATUS "SDL3: building from C:/libs/SDL")
		add_subdirectory("C:/libs/SDL" "${CMAKE_BINARY_DIR}/SDL3")
	else()
		message(STATUS "SDL3 not found, fetching" )
		include(FetchContent)
		FetchContent_Declare(SDL3
			GIT_REPOSITORY https://github.com/libsdl-org/SDL 
			GIT_TAG release-3.4.8)
		FetchContent_MakeAvailable(SDL3)
	endif()
endif()


target_link_libraries(apptwo PRIVATE Vulkan::Vulkan SDL3::SDL3)

# tell c++ where the shaders are
target_compile_definitions(apptwo PRIVATE SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

# put sdl3 next to apptwo
add_custom_command(TARGET apptwo POST_BUILD 
	COMMAND "${CMAKE_COMMAND}" -E copy $<TARGET_FILE:SDL3::SDL3-shared> $<TARGET_FILE_DIR:apptwo> VERBATIM)