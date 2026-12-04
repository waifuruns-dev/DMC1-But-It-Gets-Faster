cmake_minimum_required(VERSION 3.20)
project(dmc1_faster LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "DMC1 HD is 64-bit: configure with -A x64")
endif()

include(FetchContent)

# Dear ImGui (draws the overlay). No CMakeLists of its own, so its files are listed below.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.9)

# MinHook (hooks the game's clocks, Present and the keyboard).
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG        v1.3.4)

FetchContent_MakeAvailable(imgui)
FetchContent_GetProperties(minhook)
if(NOT minhook_POPULATED)
    FetchContent_Populate(minhook)
endif()

add_library(minhook_static STATIC
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde64.c)
target_include_directories(minhook_static PUBLIC ${minhook_SOURCE_DIR}/include)

add_library(dinput8 SHARED
    src/main.cpp
    src/proxy.cpp
    src/settings.cpp
    src/speed.cpp
    src/faster.cpp
    src/game_addrs.cpp
    src/hooks.cpp
    src/overlay.cpp
    src/input_block.cpp
    src/log.cpp
    src/dinput8.def
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp)

target_include_directories(dinput8 PRIVATE
    src
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends)

target_compile_definitions(dinput8 PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(dinput8 PRIVATE minhook_static d3d11 dxgi d3dcompiler dwmapi)

if(MSVC)
    # Static CRT: no extra redistributable needed on the player's PC.
    set_property(TARGET dinput8 minhook_static PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_link_options(dinput8 PRIVATE -static)
endif()

set_target_properties(dinput8 PROPERTIES PREFIX "" OUTPUT_NAME "dinput8")
