# dbc14 - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(dbc14 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# DBC14_PREGENERATED=ON: the recompiled C++ in generated/default/ was made earlier (on the phone or a PC, by
# `rexglue codegen`) and is simply compiled. The normal glue also re-runs codegen, which needs the game's
# default.xex: the GitHub Actions machine that builds the Android APK never has it (tools/android/, BUILD_ANDROID.md).
option(DBC14_PREGENERATED "Build from generated/default/ as it is (no codegen step)" OFF)
if(DBC14_PREGENERATED)
    include(cmake/rexglue_pregenerated.cmake)
else()
    include(generated/rexglue.cmake)
endif()

# SDL needs an explicit mapping for some DualSense HID revisions on Windows.
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/gamecontrollerdb.txt"
    "${CMAKE_CURRENT_BINARY_DIR}/gamecontrollerdb.txt" COPYONLY)

# Sources
set(DBC14_SOURCES
    src/main.cpp
    src/quit_entry.cpp
)

if(WIN32)
    list(APPEND DBC14_SOURCES src/crash_report.cpp)  # Windows crash dialog and report (crash_trace.h on Android)
endif()

if(ANDROID)
    # A shared library: SDL's Java activity (GameActivity.java) loads libmain.so and calls SDL_main (the SDK's
    # windowed_app_main_sdl.cpp, added by rexglue_configure_target). Same arrangement as the WWE 2K14 / 2K17 ports.
    add_library(dbc14 SHARED ${DBC14_SOURCES})
    set_target_properties(dbc14 PROPERTIES OUTPUT_NAME main)
elseif(WIN32)
    add_executable(dbc14 WIN32 ${DBC14_SOURCES})
else()
    add_executable(dbc14 ${DBC14_SOURCES})
endif()

# Native renderer (opt-in, docs/NATIVE_PORT_PLAN.md): a second executable, dbc14_native.exe,
# that draws the game's D3D calls through re:Blue + plume (Vulkan), taken from WWE '12 PC. It
# links the same recompiled objects; dbc14.exe (Xenos GPU emulation) is unchanged. Needs
# plume and reblue-XenosRecomp (DBC14_NATIVE_DEPS) and generated/native/shader_cache.cpp.
# Added before the SDK libraries so plume's VMA wins over rexruntime's (see WWE '12 PC).
option(DBC14_NATIVE_RENDERER "Also build dbc14_native.exe (native Vulkan renderer)" OFF)
if(DBC14_NATIVE_RENDERER)
    include(cmake/native_renderer.cmake)
    # shader_dump.cpp hooks CreateVertex/PixelShader, which re:Blue overrides too, so it stays
    # out; framerate_hook.cpp leaves its Swap hook out under SVR_NATIVE_RENDERER.
    add_executable(dbc14_native WIN32
        src/main.cpp
        src/crash_report.cpp
        src/quit_entry.cpp
        res/dbc14.rc
        res/utf8.manifest)
    dbc14_add_native_renderer(dbc14_native)
endif()

rexglue_setup_target(dbc14 GPU_PLUGINS xenos)

if(ANDROID)
    target_link_libraries(dbc14 PRIVATE android log)
    # Custom Vulkan drivers (src/android_driver.h): libadrenotools (BSD-2-Clause) is fetched into thirdparty/ by the
    # build (git clone --recursive https://github.com/bylaws/libadrenotools port/thirdparty/libadrenotools); its hook
    # libraries go into the APK.
    set(DBC14_ADRENOTOOLS "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/libadrenotools")
    if(NOT EXISTS "${DBC14_ADRENOTOOLS}/CMakeLists.txt")
        message(FATAL_ERROR "thirdparty/libadrenotools is missing (git clone --recursive https://github.com/bylaws/libadrenotools port/thirdparty/libadrenotools)")
    endif()
    if(NOT CMAKE_ANDROID_ARCH_ABI)
        set(CMAKE_ANDROID_ARCH_ABI ${ANDROID_ABI})
    endif()
    add_subdirectory("${DBC14_ADRENOTOOLS}" adrenotools EXCLUDE_FROM_ALL)
    target_link_libraries(dbc14 PRIVATE adrenotools)
    add_dependencies(dbc14 hook_impl main_hook)
    # Report every error of a pass, not the first 20 (the build machine is remote: one run should show them all).
    foreach(_dbc14_t dbc14 dbc14_recomp)
        if(TARGET ${_dbc14_t})
            target_compile_options(${_dbc14_t} PRIVATE -ferror-limit=0)
        endif()
    endforeach()
    # The recompiled code is hundreds of big files: -O2 compiles noticeably faster than Release's -O3 for little speed
    # difference on this kind of code (straight-line register arithmetic). Same as the WWE 2K17 port.
    if(TARGET dbc14_recomp)
        target_compile_options(dbc14_recomp PRIVATE -O2)
    endif()
endif()

if(DBC14_NATIVE_RENDERER)
    # dbc14_recomp only exists once codegen has written generated/ (a fresh checkout's first
    # configure doesn't have it; the build runs codegen and CMake configures again).
    if(TARGET dbc14_recomp)
        target_sources(dbc14_native PRIVATE $<TARGET_OBJECTS:dbc14_recomp>)
    endif()
    target_include_directories(dbc14_native PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${REXGLUE_ENTRYPOINT_INCLUDE_DIR})
    target_link_libraries(dbc14_native PRIVATE rex::runtime)
    add_dependencies(dbc14_native dbc14_codegen)
    rexglue_apply_target_settings(dbc14_native)
    rexglue_configure_target(dbc14_native GPU_PLUGINS xenos)
    if(MSVC)
        target_link_options(dbc14_native PRIVATE /DEBUG /OPT:REF /OPT:ICF)
    endif()
endif()

# Keep a PDB beside the release exe (not shipped) so crash/hang addresses and CPU profiles
# can be symbolized; /OPT:REF,ICF keep the exe the same as a plain release link.
if(MSVC)
    target_link_options(dbc14 PRIVATE /DEBUG /OPT:REF /OPT:ICF)
endif()
if(WIN32)
    # UTF-8 active code page: the --*_root cvars are UTF-8 and the SDK builds std::filesystem paths from them (issue #40).
    target_sources(dbc14 PRIVATE res/dbc14.rc res/utf8.manifest)
    # rc.exe dependency scanning misses the icon; rebuild the resource when it changes.
    set_source_files_properties(res/dbc14.rc PROPERTIES
        OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/res/dbc14.ico)
endif()
if(NOT DBC14_PREGENERATED)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
endif()

# Native Win32 launcher, styled after the project's WWE '12 launcher.
if(WIN32)
    set(DBC14_IMGUI_DIR "" CACHE PATH "Path to Dear ImGui sources (SDK thirdparty/imgui)")
    if(NOT DBC14_IMGUI_DIR AND REXSDK_DIR)
        set(DBC14_IMGUI_DIR "${REXSDK_DIR}/thirdparty/imgui")
    endif()
    if(NOT EXISTS "${DBC14_IMGUI_DIR}/imgui.cpp")
        message(FATAL_ERROR "Dear ImGui source path missing. Set DBC14_IMGUI_DIR to the SDK thirdparty/imgui folder.")
    endif()
    add_executable(dbc14_launcher WIN32
        src/launcher/launcher.cpp
        "${DBC14_IMGUI_DIR}/imgui.cpp"
        "${DBC14_IMGUI_DIR}/imgui_draw.cpp"
        "${DBC14_IMGUI_DIR}/imgui_tables.cpp"
        "${DBC14_IMGUI_DIR}/imgui_widgets.cpp"
        "${DBC14_IMGUI_DIR}/backends/imgui_impl_win32.cpp"
        "${DBC14_IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
        res/dbc14.rc)
    target_include_directories(dbc14_launcher PRIVATE
        "${DBC14_IMGUI_DIR}" "${DBC14_IMGUI_DIR}/backends")
    find_package(SDL3 CONFIG REQUIRED)
    target_link_libraries(dbc14_launcher PRIVATE SDL3::SDL3-static d3d11 dxgi d3dcompiler shell32 ole32 oleaut32 dwmapi winmm setupapi imm32 version cfgmgr32 winhttp)
    set_target_properties(dbc14_launcher PROPERTIES OUTPUT_NAME "Don Bradman Cricket 14 Launcher")
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" DBC14_VERSION LIMIT_COUNT 1)
    target_compile_definitions(dbc14_launcher PRIVATE DBC14_VERSION="${DBC14_VERSION}")
    add_dependencies(dbc14 dbc14_launcher)
endif()

# Optional D3D call census for identifying Don Bradman Cricket 14's title-specific XDK entry points.
# The window is anchored by the only VdSwap caller: sub_82BADF20 in the TU4 code (sub_82BA5FA8 in
# the base game). TU4 moves this library by about +0x8000; WWE '12's D3D functions span about
# -0x9600..+0x1B00 around its Swap, hence the default 0x82B9C000-0x82BB8000 (564 functions).
option(DBC14_D3D_CENSUS "Instrument the initial Don Bradman Cricket 14 D3D address window" OFF)
if(DBC14_D3D_CENSUS AND NOT DBC14_PREGENERATED)
    set(DBC14_D3D_CENSUS_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/dbc14_d3d_census.cpp")
    add_custom_command(
        OUTPUT "${DBC14_D3D_CENSUS_SOURCE}"
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_d3d_census.py"
            --register "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/dbc14_register.cpp"
            --out "${DBC14_D3D_CENSUS_SOURCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/dbc14_register.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_d3d_census.py"
        COMMENT "Generating the Don Bradman Cricket 14 D3D census hooks"
        VERBATIM
    )
    add_custom_target(dbc14_d3d_census_codegen DEPENDS "${DBC14_D3D_CENSUS_SOURCE}")
    add_dependencies(dbc14_d3d_census_codegen dbc14_codegen)
    target_sources(dbc14 PRIVATE "${DBC14_D3D_CENSUS_SOURCE}")
    add_dependencies(dbc14 dbc14_d3d_census_codegen)
endif()

# ReXGlue can emit a fatal stub for conditional branches whose destination is
# present as a local label in the same generated function. Patch those specific
# cases to a normal local goto after codegen and before compiling the sources.
if(NOT DBC14_PREGENERATED)  # (pregenerated: tools/android/build_game.sh runs patch_codegen.py itself)
add_custom_target(dbc14_patch_codegen
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_codegen.py"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Repairing local branches in generated code"
    VERBATIM
)
add_dependencies(dbc14_patch_codegen dbc14_codegen)
if(TARGET dbc14_recomp)
    add_dependencies(dbc14_recomp dbc14_patch_codegen)
endif()
add_dependencies(dbc14 dbc14_patch_codegen)
endif()

if(NOT ANDROID)
# Keep runtime settings beside the executable, where ReXApp loads dbc14.toml.
set_property(TARGET dbc14 APPEND PROPERTY LINK_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/dbc14_runtime.toml"
)
add_custom_command(TARGET dbc14 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/dbc14_runtime.toml"
        "$<TARGET_FILE_DIR:dbc14>/dbc14.toml"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/launch-dbc14.bat"
        "$<TARGET_FILE_DIR:dbc14>/Lancer Don Bradman Cricket 14.bat"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/launch-dbc14-no-obs.bat"
        "$<TARGET_FILE_DIR:dbc14>/Lancer Don Bradman Cricket 14 - sans OBS.bat"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/launch-dbc14-sdl.bat"
        "$<TARGET_FILE_DIR:dbc14>/Lancer Don Bradman Cricket 14 - manette SDL.bat"
    VERBATIM
)
endif()  # NOT ANDROID
