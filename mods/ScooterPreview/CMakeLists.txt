add_library(ScooterPreview SHARED preview.cpp)
target_compile_definitions(ScooterPreview PRIVATE VISE_CORE_HAS_DX12_OVERLAY=1 VISE_BUILDING_CORE_DLL)
target_link_libraries(ScooterPreview PRIVATE vise::dx12_overlay)

add_executable(CheckCards preview.cpp)
target_compile_definitions(CheckCards PRIVATE CHECK)
add_custom_command(TARGET CheckCards POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:CheckCards>")
add_test(NAME VehicleCards COMMAND CheckCards WORKING_DIRECTORY "$<TARGET_FILE_DIR:CheckCards>")
target_include_directories(ScooterPreview PRIVATE "${PROJECT_BINARY_DIR}")
target_include_directories(CheckCards PRIVATE "${PROJECT_BINARY_DIR}")
