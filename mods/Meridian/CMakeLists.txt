add_library(Meridian SHARED meridian.cpp)
target_include_directories(Meridian PRIVATE "${PROJECT_SOURCE_DIR}/third_party/vise/sdk/include")
target_compile_definitions(Meridian PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_options(Meridian PRIVATE /INCREMENTAL:NO /OPT:REF /OPT:ICF)
