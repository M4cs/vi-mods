cmake_minimum_required(VERSION 3.24)
project(VIMods LANGUAGES C CXX)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use Visual Studio with an x64 Windows SDK.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_compile_options(/EHsc /utf-8 /bigobj $<$<CONFIG:Release>:/O2> $<$<CONFIG:Release>:/Gy>)
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)

# One native profile, script scheduler and DX12 overlay for every mod.
set(host "${PROJECT_SOURCE_DIR}/mods/ViCore")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${host}/prepare.py" "${host}/frame_host.h"
    third_party/vise/core/src/core_dll.cpp third_party/vise/core/src/dx12_imgui_overlay.cpp
    third_party/vise/profiles/1.0.2.1.json third_party/vise/profiles/natives.1.0.2.1.json)
execute_process(COMMAND "${Python3_EXECUTABLE}" "${host}/prepare.py" "${PROJECT_BINARY_DIR}"
    COMMAND_ERROR_IS_FATAL ANY)
set(VISE_BUILD_CORE ON CACHE BOOL "" FORCE)
set(FETCHCONTENT_SOURCE_DIR_VISE_IMGUI "${PROJECT_SOURCE_DIR}/third_party/imgui")
add_subdirectory(third_party/vise runtime EXCLUDE_FROM_ALL)
target_include_directories(vise_dx12_overlay PRIVATE "${host}")
get_target_property(overlay_src vise_dx12_overlay SOURCES)
list(REMOVE_ITEM overlay_src src/dx12_imgui_overlay.cpp)
list(APPEND overlay_src "${PROJECT_BINARY_DIR}/overlay.cpp")
set_property(TARGET vise_dx12_overlay PROPERTY SOURCES "${overlay_src}")

enable_testing()
include_directories(shared)
file(GLOB mod_files CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "mods/*/CMakeLists.txt")
foreach(file IN LISTS mod_files)
    get_filename_component(dir "${file}" DIRECTORY)
    add_subdirectory("${dir}")
endforeach()

add_executable(Check mods/Coastline/check.cpp mods/Coastline/hud.cpp mods/ViCore/fonts.cpp)
target_include_directories(Check PRIVATE third_party/vi_stance/include "${PROJECT_BINARY_DIR}" mods/Meridian mods/ViCore)
target_link_libraries(Check PRIVATE vise::dx12_overlay vise::luau_host_api)
target_compile_definitions(Check PRIVATE VI_TEST VISE_CORE_HAS_DX12_OVERLAY=1 VISE_BUILDING_CORE_DLL NOMINMAX WIN32_LEAN_AND_MEAN)
add_dependencies(Check ViCore Coastline Meridian)
add_test(NAME DashboardAndGPS COMMAND Check WORKING_DIRECTORY "$<TARGET_FILE_DIR:Check>")
