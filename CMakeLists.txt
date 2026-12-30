cmake_minimum_required(VERSION 3.21)
project(kh2dm VERSION 0.4.0 LANGUAGES CXX)
if(NOT MSVC)
 message(FATAL_ERROR "kh2dm requires MSVC on Windows.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
string(TIMESTAMP KH2DM_BUILD_TIMESTAMP "%Y-%m-%dT%H:%M:%SZ" UTC)
if(NOT DEFINED KH2DM_BUILD_SHA)
 set(KH2DM_BUILD_SHA "unknown")
endif()
include(FetchContent)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.9b GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)
add_library(kh2dm_imgui STATIC
 ${imgui_SOURCE_DIR}/imgui.cpp
 ${imgui_SOURCE_DIR}/imgui_draw.cpp
 ${imgui_SOURCE_DIR}/imgui_tables.cpp
 ${imgui_SOURCE_DIR}/imgui_widgets.cpp
 ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
 ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(kh2dm_imgui PUBLIC ${imgui_SOURCE_DIR})
target_compile_definitions(kh2dm_imgui PRIVATE UNICODE _UNICODE)
# kh2dm is an ISO/VFS/override manager and external-runtime launcher.
# No placeholder scene or in-process game renderer is built.
add_executable(kh2dm WIN32 src/main.cpp src/menu_tabs.cpp src/kh2_addresses.cpp src/game_runtime.cpp src/pine_client.cpp src/run_variants.cpp src/iso_reader.cpp src/archive_extractor.cpp src/vfs.cpp src/kh2_idx.cpp)
target_include_directories(kh2dm PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" ${imgui_SOURCE_DIR})
target_compile_definitions(kh2dm PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN KH2DM_BUILD_SHA=\"${KH2DM_BUILD_SHA}\" KH2DM_BUILD_TIMESTAMP=\"${KH2DM_BUILD_TIMESTAMP}\")
target_compile_options(kh2dm PRIVATE /W4 /permissive- /EHsc)
target_link_libraries(kh2dm PRIVATE kh2dm_imgui Comdlg32 d3d11 dxgi ole32 shell32 ws2_32)
include(CTest)
if(BUILD_TESTING)
 add_executable(kh2dm_smoke_test tests/smoke_test.cpp src/kh2_addresses.cpp src/menu_tabs.cpp src/run_variants.cpp src/iso_reader.cpp src/archive_extractor.cpp src/vfs.cpp src/kh2_idx.cpp)
 target_include_directories(kh2dm_smoke_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" ${imgui_SOURCE_DIR})
 target_compile_definitions(kh2dm_smoke_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
 target_compile_options(kh2dm_smoke_test PRIVATE /W4 /permissive-)
 target_link_libraries(kh2dm_smoke_test PRIVATE kh2dm_imgui d3d11)
 add_test(NAME kh2dm_smoke_test COMMAND kh2dm_smoke_test)
endif()
