cmake_minimum_required(VERSION 3.20)
project(cs2_overlay LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

string(RANDOM LENGTH 16 ALPHABET 0123456789ABCDEF RITMADA_BUILD_SEED_HEX)
set(RITMADA_OUTPUT_NAME "display_host" CACHE STRING "Output binary name")

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.8
)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)

FetchContent_MakeAvailable(imgui nlohmann_json)

add_library(imgui_dx11 STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(imgui_dx11 PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

target_compile_definitions(imgui_dx11 PUBLIC
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
)

if(MSVC)
    target_compile_options(imgui_dx11 PRIVATE /W0)
else()
    target_compile_options(imgui_dx11 PRIVATE -w)
endif()

add_library(cs2_core STATIC
    src/memory/process_memory.cpp
    src/memory/pattern_scanner.cpp
    src/stealth/native_api.cpp
    src/config/offsets.cpp
    src/config/app_config.cpp
    src/game/math.cpp
    src/game/entity_snapshot.cpp
    src/game/snapshot_worker.cpp
    src/features/rage_controller.cpp
    src/features/skin_changer.cpp
)

target_include_directories(cs2_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(cs2_core PUBLIC
    nlohmann_json::nlohmann_json
    psapi
    user32
)

target_compile_definitions(cs2_core PUBLIC
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
    RITMADA_BUILD_SEED=0x${RITMADA_BUILD_SEED_HEX}ULL
)

if(MSVC)
    target_compile_options(cs2_core PRIVATE /W4)
else()
    target_compile_options(cs2_core PRIVATE -Wall -Wextra -fno-ident -fdata-sections -ffunction-sections)
endif()

add_executable(cs2_overlay
    src/main.cpp
    src/ui/overlay_window.cpp
    src/ui/dx11_renderer.cpp
    src/ui/theme.cpp
    src/ui/widgets.cpp
    src/ui/icons.cpp
    src/ui/menu.cpp
    src/features/esp_renderer.cpp
    src/features/radar_widget.cpp
    src/features/combat_controller.cpp
    src/features/world_and_glow.cpp
    src/features/hud_widgets.cpp
)

target_link_libraries(cs2_overlay PRIVATE
    cs2_core
    imgui_dx11
    nlohmann_json::nlohmann_json
    d3d11
    dxgi
    d3dcompiler
    dwmapi
    gdi32
    user32
    psapi
    shell32
)

set_target_properties(cs2_overlay PROPERTIES OUTPUT_NAME "${RITMADA_OUTPUT_NAME}")

if(MSVC)
    target_compile_options(cs2_overlay PRIVATE /W4)
    target_link_options(cs2_overlay PRIVATE $<$<CONFIG:Release>:/OPT:REF;/OPT:ICF;/DEBUG:NONE>)
else()
    target_compile_options(cs2_overlay PRIVATE -Wall -Wextra -fno-ident -fdata-sections -ffunction-sections)
    target_link_options(cs2_overlay PRIVATE $<$<CONFIG:Release>:-s;-Wl,--gc-sections>)
endif()

add_library(cs2_core_safe STATIC
    src/memory/process_memory.cpp
    src/memory/pattern_scanner.cpp
    src/stealth/native_api.cpp
    src/config/offsets.cpp
    src/config/app_config.cpp
    src/game/math.cpp
    src/game/entity_snapshot.cpp
    src/game/snapshot_worker.cpp
    src/features/rage_controller.cpp
    src/features/skin_changer.cpp
)

target_include_directories(cs2_core_safe PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(cs2_core_safe PUBLIC
    nlohmann_json::nlohmann_json
    psapi
    user32
)

target_compile_definitions(cs2_core_safe PUBLIC
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
    RITMADA_BUILD_SEED=0x${RITMADA_BUILD_SEED_HEX}ULL
    RITMADA_READ_ONLY_ONLY=1
)

if(MSVC)
    target_compile_options(cs2_core_safe PRIVATE /W4)
else()
    target_compile_options(cs2_core_safe PRIVATE -Wall -Wextra -fno-ident -fdata-sections -ffunction-sections)
endif()

add_executable(cs2_overlay_safe
    src/main.cpp
    src/ui/overlay_window.cpp
    src/ui/dx11_renderer.cpp
    src/ui/theme.cpp
    src/ui/widgets.cpp
    src/ui/icons.cpp
    src/ui/menu.cpp
    src/features/esp_renderer.cpp
    src/features/radar_widget.cpp
    src/features/combat_controller.cpp
    src/features/world_and_glow.cpp
    src/features/hud_widgets.cpp
)

target_link_libraries(cs2_overlay_safe PRIVATE
    cs2_core_safe
    imgui_dx11
    nlohmann_json::nlohmann_json
    d3d11
    dxgi
    d3dcompiler
    dwmapi
    gdi32
    user32
    psapi
    shell32
)

target_compile_definitions(cs2_overlay_safe PRIVATE RITMADA_READ_ONLY_ONLY=1)
set_target_properties(cs2_overlay_safe PROPERTIES OUTPUT_NAME "display_host_safe")

if(MSVC)
    target_compile_options(cs2_overlay_safe PRIVATE /W4)
    target_link_options(cs2_overlay_safe PRIVATE $<$<CONFIG:Release>:/OPT:REF;/OPT:ICF;/DEBUG:NONE>)
else()
    target_compile_options(cs2_overlay_safe PRIVATE -Wall -Wextra -fno-ident -fdata-sections -ffunction-sections)
    target_link_options(cs2_overlay_safe PRIVATE $<$<CONFIG:Release>:-s;-Wl,--gc-sections>)
endif()

add_executable(cs2_core_tests
    tests/core_tests.cpp
)

target_link_libraries(cs2_core_tests PRIVATE
    cs2_core
    nlohmann_json::nlohmann_json
)

if(MSVC)
    target_compile_options(cs2_core_tests PRIVATE /W4)
else()
    target_compile_options(cs2_core_tests PRIVATE -Wall -Wextra)
endif()

enable_testing()
add_test(NAME cs2_core_tests COMMAND cs2_core_tests)
