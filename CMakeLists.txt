cmake_minimum_required(VERSION 3.14)
project(ltc_area_light LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # for VSCode IntelliSense
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# --- System libraries (install in WSL via: sudo apt install libglfw3-dev libglew-dev libglm-dev) ---
find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_search_module(GLFW REQUIRED glfw3)
pkg_search_module(GLEW REQUIRED glew)
# glm is header-only and installed under /usr/include (a default include path),
# so no find_package is needed. (Its shipped glmConfig.cmake also breaks on
# CMake 4.x: "Compatibility with CMake < 3.5 has been removed".)

# --- Dear ImGui (control panel) pulled at configure time ---
include(FetchContent)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.5)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${GLFW_INCLUDE_DIRS})
target_link_libraries(imgui PUBLIC ${GLFW_LIBRARIES})

# --- Main demo ---
add_executable(ltc_demo src/main.cpp)
target_include_directories(ltc_demo PRIVATE
    ${OPENGL_INCLUDE_DIRS} ${GLFW_INCLUDE_DIRS} ${GLEW_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/data)
target_link_libraries(ltc_demo PRIVATE
    imgui ${OPENGL_LIBRARIES} ${GLEW_LIBRARIES} ${GLFW_LIBRARIES})

# Absolute path to the source tree so shaders/data load regardless of CWD.
target_compile_definitions(ltc_demo PRIVATE PROJECT_ROOT="${CMAKE_SOURCE_DIR}")
