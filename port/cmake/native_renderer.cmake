# Don Bradman Cricket 14 native renderer, taken from WWE '12 PC (iMrBurn/wwe12-pc, GPL-3.0), itself adapted from re:Blue, BSD-3-Clause, see src/reblue/LICENSE.reblue, through
# nefariousjosiah's SvR 2008-2010 ports, GPL-3.0).
#
# Draws through plume (Vulkan) by observing the game's XDK D3D functions, instead of emulating
# the Xenos GPU. Game shaders come precompiled from generated/native/shader_cache.cpp: the
# shaders extracted from the game files (tools/find_shaders.py --bpe) converted with the patched
# reblue-XenosRecomp (see the README).
#
# The renderer's sources go straight into the executable: its REX_HOOK overrides are strong
# definitions nothing else references, so a static library would drop them at link time.

enable_language(C)  # zstd and xxHash are C

set(DBC14_NATIVE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
# plume and reblue-XenosRecomp, cloned at the commits WWE '12 PC pins and patched with its patches
# (see docs/NATIVE_PORT_PLAN.md). Only needed for the native executable.
set(DBC14_NATIVE_DEPS "${CMAKE_CURRENT_SOURCE_DIR}/../../native-deps" CACHE PATH
    "Folder holding plume and reblue-XenosRecomp for the native renderer")
set(DBC14_RECOMP_DIR "${DBC14_NATIVE_DEPS}")
set(DBC14_XENOS_DIR "${DBC14_RECOMP_DIR}/reblue-XenosRecomp")
set(DBC14_PLUME_DIR "${DBC14_RECOMP_DIR}/plume")
set(DBC14_NATIVE_GEN "${CMAKE_BINARY_DIR}/native_gen")

# Rendering hardware interface: Vulkan. plume's D3D12 backend stays off, as in the SvR ports.
set(PLUME_D3D12_ENABLED OFF CACHE BOOL "" FORCE)
add_subdirectory("${DBC14_PLUME_DIR}" "${CMAKE_BINARY_DIR}/plume" EXCLUDE_FROM_ALL)

# Small third-party pieces the renderer uses.
add_library(dbc14_native_thirdparty STATIC
    "${DBC14_NATIVE_ROOT}/third_party/reblue_thirdparty/zstd/zstddeclib.c"
    "${DBC14_XENOS_DIR}/thirdparty/xxHash/xxhash.c"
    "${DBC14_XENOS_DIR}/thirdparty/smol-v/source/smolv.cpp")
target_include_directories(dbc14_native_thirdparty PUBLIC
    "${DBC14_NATIVE_ROOT}/third_party/reblue_thirdparty/zstd"
    "${DBC14_XENOS_DIR}/thirdparty/xxHash"
    "${DBC14_XENOS_DIR}/thirdparty/smol-v/source")

# Game shaders are converted on the player's PC (option chosen on 2026-10-27: no game-derived data
# in any package). XenosRecomp's translator (MIT) is built into the executable; DXC's
# dxcompiler.dll (shipped beside the exe) turns its HLSL into SPIR-V; the result is kept in
# cache/native_shaders.bin next to the exe (src/native/dbc14_shader_cache.cpp).
add_library(dbc14_xenosrecomp STATIC
    "${DBC14_XENOS_DIR}/XenosRecomp/shader_recompiler.cpp"
    "${DBC14_NATIVE_ROOT}/src/native_xr/xenos_translate.cpp")
# XenosRecomp's own fmt (header-only) stays private: the SDK's spdlog links another fmt build.
target_include_directories(dbc14_xenosrecomp PRIVATE
    "${DBC14_XENOS_DIR}/XenosRecomp"
    "${DBC14_XENOS_DIR}/thirdparty/fmt/include"
    "${DBC14_XENOS_DIR}/thirdparty/zstd/lib"
    "${DBC14_XENOS_DIR}/thirdparty/xxHash")
target_include_directories(dbc14_xenosrecomp PUBLIC
    "${DBC14_NATIVE_ROOT}/src/native_xr"
    "${DBC14_XENOS_DIR}/thirdparty/dxc-bin/inc"
    "${DBC14_XENOS_DIR}/thirdparty/smol-v/source")
target_compile_definitions(dbc14_xenosrecomp PRIVATE REBLUE_RECOMP FMT_HEADER_ONLY _CRT_SECURE_NO_WARNINGS)
if(MSVC)
    target_compile_options(dbc14_xenosrecomp PRIVATE "/FI${DBC14_XENOS_DIR}/XenosRecomp/pch.h"
        /clang:-Wno-switch /clang:-Wno-unused-variable /clang:-Wno-null-arithmetic)
else()
    target_compile_options(dbc14_xenosrecomp PRIVATE -include "${DBC14_XENOS_DIR}/XenosRecomp/pch.h"
        -Wno-switch -Wno-unused-variable -Wno-null-arithmetic -fms-extensions)
endif()
# The HLSL prelude XenosRecomp prepends to every shader (shader_common.h), embedded as bytes.
file(READ "${DBC14_XENOS_DIR}/XenosRecomp/shader_common.h" _common_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _common_bytes "${_common_hex}")
file(WRITE "${DBC14_NATIVE_GEN}/shader_common_text.inc" "${_common_bytes}")
set(DBC14_DXCOMPILER_DLL "${DBC14_XENOS_DIR}/thirdparty/dxc-bin/bin/x64/dxcompiler.dll")

# Host shaders (copy, ImGui overlay, MSAA resolve, gamma) compiled to SPIR-V headers with the
# DXC shipped in reblue-XenosRecomp (the Windows SDK's dxc has no SPIR-V backend).
set(DBC14_DXC "${DBC14_XENOS_DIR}/thirdparty/dxc-bin/bin/x64/dxc.exe")
set(DBC14_HLSL_DIR "${DBC14_NATIVE_ROOT}/src/reblue/gpu/shaders/hlsl")
set(DBC14_HOST_SHADER_HEADERS "")
function(dbc14_host_shader STEM PROFILE)
    file(GLOB hlsl_includes "${DBC14_HLSL_DIR}/*.hlsli")
    set(args -spirv -fvk-use-dx-layout)
    if(PROFILE MATCHES "^vs")
        list(APPEND args -fvk-invert-y)
    endif()
    set(out "${DBC14_NATIVE_GEN}/src/gpu/shaders/hlsl/${STEM}.hlsl.spirv.h")
    add_custom_command(
        OUTPUT "${out}"
        COMMAND "${DBC14_DXC}" -T ${PROFILE} -HV 2021 -all-resources-bound -Wno-ignored-attributes
                ${args} -I "${DBC14_NATIVE_ROOT}" -Fh "${out}" "${DBC14_HLSL_DIR}/${STEM}.hlsl"
                -Vn g_${STEM}_spirv
        DEPENDS "${DBC14_HLSL_DIR}/${STEM}.hlsl" ${hlsl_includes}
        COMMENT "Compiling ${STEM}.hlsl (${PROFILE}, SPIR-V)"
        VERBATIM)
    set(DBC14_HOST_SHADER_HEADERS ${DBC14_HOST_SHADER_HEADERS} "${out}" PARENT_SCOPE)
endfunction()
foreach(shader IN ITEMS copy_vs imgui_vs)
    dbc14_host_shader(${shader} vs_6_0)
endforeach()
foreach(shader IN ITEMS copy_color_ps copy_depth_ps gamma_correction_ps pfx_occlusion_count_ps
        imgui_ps resolve_msaa_color_2x resolve_msaa_color_4x resolve_msaa_color_8x
        resolve_msaa_depth_2x resolve_msaa_depth_4x resolve_msaa_depth_8x)
    dbc14_host_shader(${shader} ps_6_0)
endforeach()

file(GLOB_RECURSE DBC14_NATIVE_SOURCES CONFIGURE_DEPENDS
    "${DBC14_NATIVE_ROOT}/src/reblue/*.cpp" "${DBC14_NATIVE_ROOT}/src/reblue/*.h"
    "${DBC14_NATIVE_ROOT}/src/native/*.cpp" "${DBC14_NATIVE_ROOT}/src/native/*.h")

function(dbc14_add_native_renderer target)
    # No generated/native/shader_cache.cpp here: it would put game-derived shaders in the exe.
    target_sources(${target} PRIVATE
        ${DBC14_NATIVE_SOURCES}
        ${DBC14_HOST_SHADER_HEADERS})
    target_compile_definitions(${target} PRIVATE DBC14_RUNTIME_SHADERS=1)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DBC14_DXCOMPILER_DLL}"
            "$<TARGET_FILE_DIR:${target}>/dxcompiler.dll"
        VERBATIM)
    target_include_directories(${target} PRIVATE
        "${DBC14_NATIVE_ROOT}/src/reblue"
        "${DBC14_NATIVE_ROOT}/src/native"
        "${DBC14_NATIVE_GEN}"
        "${DBC14_PLUME_DIR}"
        "${DBC14_XENOS_DIR}/XenosRecomp"
    )
    target_compile_definitions(${target} PRIVATE SVR_NATIVE_RENDERER=1)
    # Don Bradman Cricket 14's addresses for the D3D functions re:Blue's hooks name (D3DDevice_Clear -> sub_...).
    if(MSVC)
        set(_names_include "/FI${DBC14_NATIVE_ROOT}/src/native/dbc14_d3d_names.h")
    else()
        set(_names_include "-include;${DBC14_NATIVE_ROOT}/src/native/dbc14_d3d_names.h")
    endif()
    set_source_files_properties(${DBC14_NATIVE_SOURCES} PROPERTIES COMPILE_OPTIONS "${_names_include}")
    target_link_libraries(${target} PRIVATE plume dbc14_native_thirdparty dbc14_xenosrecomp rex::o1heap)
    # Linker map: names recompiled functions in crash stacks.
    if(MSVC)
        target_link_options(${target} PRIVATE "/MAP:${CMAKE_BINARY_DIR}/dbc14_native.map")
    elseif(WIN32)
        target_link_options(${target} PRIVATE "-Wl,/MAP:${CMAKE_BINARY_DIR}/dbc14_native.map")
    else()
        target_link_options(${target} PRIVATE "-Wl,-Map=${CMAKE_BINARY_DIR}/dbc14_native.map")
    endif()
endfunction()
