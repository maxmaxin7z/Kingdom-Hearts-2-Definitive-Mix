cmake_minimum_required(VERSION 3.21)
project(kh2dm VERSION 0.4.0 LANGUAGES CXX)
if(NOT MSVC)
 message(FATAL_ERROR "kh2dm requires MSVC on Windows.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(FetchContent)\nfile(GLOB WINDOWS_SDK_FXC_HINTS "C:/Program Files (x86)/Windows Kits/10/bin/*/x64")\nfind_program(FXC_EXECUTABLE NAMES fxc.exe HINTS ${WINDOWS_SDK_FXC_HINTS})\nif(NOT FXC_EXECUTABLE)\n message(FATAL_ERROR "fxc.exe was not found in the Windows SDK.")\nendif()\nset(KH2DM_SHADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated_shaders")\nfile(MAKE_DIRECTORY "${KH2DM_SHADER_DIR}")\nset(KH2DM_SHADER_OUTPUTS)\nforeach(SHADER IN ITEMS "scene_vs|VSMain|vs_4_0" "scene_ps|PSMain|ps_4_0" "background_vs|VSBackground|vs_4_0" "background_ps|PSBackground|ps_4_0")\n string(REPLACE "|" ";" PARTS "${SHADER}")\n list(GET PARTS 0 SHADER_NAME)\n list(GET PARTS 1 SHADER_ENTRY)\n list(GET PARTS 2 SHADER_PROFILE)\n set(SHADER_HEADER "${KH2DM_SHADER_DIR}/${SHADER_NAME}.h")\n add_custom_command(OUTPUT "${SHADER_HEADER}"\n  COMMAND "${FXC_EXECUTABLE}" /nologo /E ${SHADER_ENTRY} /T ${SHADER_PROFILE} /Fh "${SHADER_HEADER}" /Vn g_${SHADER_NAME} /O3 "${CMAKE_CURRENT_SOURCE_DIR}/src/scene.hlsl"\n  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/scene.hlsl"\n  VERBATIM)\n list(APPEND KH2DM_SHADER_OUTPUTS "${SHADER_HEADER}")\nendforeach()\nadd_custom_target(kh2dm_shaders DEPENDS ${KH2DM_SHADER_OUTPUTS})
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
add_executable(kh2dm WIN32 src/main.cpp src/renderer_dx11.cpp src/iso_reader.cpp src/archive_extractor.cpp src/vfs.cpp src/kh2_idx.cpp)
add_dependencies(kh2dm kh2dm_shaders)\ntarget_include_directories(kh2dm PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${KH2DM_SHADER_DIR}" ${imgui_SOURCE_DIR})
target_compile_definitions(kh2dm PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(kh2dm PRIVATE /W4 /permissive- /EHsc)
target_link_libraries(kh2dm PRIVATE kh2dm_imgui Comdlg32 d3d11 dxgi windowscodecs ole32 shell32)
include(CTest)
if(BUILD_TESTING)
 add_executable(kh2dm_smoke_test tests/smoke_test.cpp src/iso_reader.cpp src/archive_extractor.cpp src/vfs.cpp src/kh2_idx.cpp)
 target_include_directories(kh2dm_smoke_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
 target_compile_definitions(kh2dm_smoke_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
 target_compile_options(kh2dm_smoke_test PRIVATE /W4 /permissive-)
 target_link_libraries(kh2dm_smoke_test PRIVATE d3d11)
 add_test(NAME kh2dm_smoke_test COMMAND kh2dm_smoke_test)
endif()
