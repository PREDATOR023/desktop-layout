cmake_minimum_required(VERSION 3.20)
project(cs2_ui_preview LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The DirectX 11 preview requires Windows.")
endif()

get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(IMGUI_SOURCE_DIR "${PROJECT_ROOT}/build/_deps/imgui-src" CACHE PATH
    "Path to a local copy of Dear ImGui v1.91.8")
if(NOT EXISTS "${IMGUI_SOURCE_DIR}/imgui.cpp" OR
   NOT EXISTS "${IMGUI_SOURCE_DIR}/backends/imgui_impl_dx11.cpp")
    message(FATAL_ERROR "Set IMGUI_SOURCE_DIR to an existing Dear ImGui source directory.")
endif()

add_executable(cs2_ui_preview WIN32
    main.cpp
    "${PROJECT_ROOT}/src/ui/dx11_renderer.cpp"
    "${IMGUI_SOURCE_DIR}/imgui.cpp"
    "${IMGUI_SOURCE_DIR}/imgui_draw.cpp"
    "${IMGUI_SOURCE_DIR}/imgui_tables.cpp"
    "${IMGUI_SOURCE_DIR}/imgui_widgets.cpp"
    "${IMGUI_SOURCE_DIR}/backends/imgui_impl_win32.cpp"
    "${IMGUI_SOURCE_DIR}/backends/imgui_impl_dx11.cpp"
)
target_compile_features(cs2_ui_preview PRIVATE cxx_std_20)
target_compile_definitions(cs2_ui_preview PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_include_directories(cs2_ui_preview PRIVATE
    "${PROJECT_ROOT}/src" "${IMGUI_SOURCE_DIR}" "${IMGUI_SOURCE_DIR}/backends"
)
target_link_libraries(cs2_ui_preview PRIVATE d3d11 dxgi d3dcompiler dwmapi gdi32 user32)

if(MSVC)
    target_compile_options(cs2_ui_preview PRIVATE /utf-8)
elseif(MINGW)
    target_link_options(cs2_ui_preview PRIVATE -static)
endif()

enable_testing()
add_test(NAME preview_startup_and_resize COMMAND cs2_ui_preview --smoke-test)
set_tests_properties(preview_startup_and_resize PROPERTIES TIMEOUT 15)
