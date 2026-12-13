set(video shell32 uuid ole32 windowscodecs mfplat mfreadwrite mfuuid user32)
add_executable(CheckDirector check.cpp)
target_compile_definitions(CheckDirector PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(CheckDirector PRIVATE ${video})
add_test(NAME DirectorTimeline COMMAND CheckDirector)

add_executable(CheckDirectorSession check_session.cpp)
target_compile_definitions(CheckDirectorSession PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(CheckDirectorSession PRIVATE vise::sdk ${video})
add_test(NAME DirectorCamera COMMAND CheckDirectorSession)

add_executable(CheckDirectorGPU check_gpu.cpp)
target_compile_definitions(CheckDirectorGPU PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(CheckDirectorGPU PRIVATE ${video} d3d12 dxgi)

add_library(Director SHARED director.cpp)
target_compile_definitions(Director PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(Director PRIVATE vise::sdk ${video} xinput9_1_0)
