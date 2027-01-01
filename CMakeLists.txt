cmake_minimum_required(VERSION 4.2)

# MPCVR_BUILD_ALL configures four inner builds (MSVC and Clang, x86 and x64).
# Each inner build includes this file again with MPCVR_BUILD_ALL left OFF.
option(MPCVR_BUILD_ALL "Build x86 and x64 MPC Video Renderer with both MSVC and Clang" OFF)

if(MPCVR_BUILD_ALL)
    project(MpcVideoRenderer LANGUAGES NONE)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/MatrixBuild.cmake")
    return()
endif()

set(CMAKE_MFC_FLAG 1)
project(MpcVideoRenderer LANGUAGES C CXX RC)

if(NOT WIN32)
    message(FATAL_ERROR "MPC Video Renderer is a Windows DirectShow filter.")
endif()

if(NOT MSVC)
    message(FATAL_ERROR
        "MPC Video Renderer builds with MSVC or clang-cl (the Visual Studio ClangCL toolset). "
        "Configure with the Visual Studio generator, or pass -T ClangCL for Clang.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "MPC Video Renderer builds for x86 and x64 only.")
endif()

# /std:c++latest and /std:clatest are the newest modes MSVC and this clang-cl share.
# Named /std:c++23 is ignored by clang-cl 22, and MSVC ignores /std:c23.
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(MPCVR_COMPILER_TAG "clang")
else()
    set(MPCVR_COMPILER_TAG "msvc")
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPCVR_ARCH_NAME "x64")
    set(MPCVR_OUTPUT_NAME "MpcVideoRenderer64")
else()
    set(MPCVR_ARCH_NAME "x86")
    set(MPCVR_OUTPUT_NAME "MpcVideoRenderer")
endif()

message(STATUS "MPC Video Renderer ${MPCVR_COMPILER_TAG} ${MPCVR_ARCH_NAME}: /std:clatest /std:c++latest")

set(MPCVR_ROOT "${CMAKE_SOURCE_DIR}")
set(MPCVR_SOURCE "${MPCVR_ROOT}/Source")
set(MPCVR_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${MPCVR_GENERATED}")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${MPCVR_SOURCE}/MpcVideoRenderer.rc"
    "${MPCVR_SOURCE}/res/MpcVideoRenderer.rc2"
    "${MPCVR_ROOT}/external/BaseClasses/wxdebug.cpp")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -DROOT=${MPCVR_ROOT} -P "${MPCVR_ROOT}/cmake/WriteRevision.cmake"
    RESULT_VARIABLE MPCVR_REVISION_RC)
if(NOT MPCVR_REVISION_RC EQUAL 0)
    message(FATAL_ERROR "Failed to write revision.h")
endif()

add_custom_target(mpcvr_revision
    COMMAND "${CMAKE_COMMAND}" -DROOT=${MPCVR_ROOT} -P "${MPCVR_ROOT}/cmake/WriteRevision.cmake"
    BYPRODUCTS "${MPCVR_ROOT}/revision.h"
    COMMENT "Writing revision.h"
    VERBATIM)

include("${MPCVR_ROOT}/cmake/Shaders.cmake")

function(mpcvr_rc_path out_var path)
    file(TO_NATIVE_PATH "${path}" native_path)
    string(REPLACE "\\" "\\\\" escaped_path "${native_path}")
    set(${out_var} "${escaped_path}" PARENT_SCOPE)
endfunction()

mpcvr_rc_path(MPCVR_RC2_PATH "${MPCVR_GENERATED}/MpcVideoRenderer.rc2")
mpcvr_rc_path(MPCVR_SHADER_RC_DIR "${MPCVR_SHADER_OUTPUT_DIR}")
mpcvr_rc_path(MPCVR_DITHER_PATH "${MPCVR_SOURCE}/res/dither32x32float16.bin")
mpcvr_rc_path(MPCVR_HLSL_DIR "${MPCVR_ROOT}/Shaders/convert")
mpcvr_rc_path(MPCVR_VERSION_PATH "${MPCVR_ROOT}/Include/Version.h")

file(READ "${MPCVR_SOURCE}/MpcVideoRenderer.rc" MPCVR_RC_CONTENTS)
string(REPLACE "#include \"res\\MpcVideoRenderer.rc2\""
    "#include \"${MPCVR_RC2_PATH}\""
    MPCVR_RC_CONTENTS "${MPCVR_RC_CONTENTS}")
file(WRITE "${MPCVR_GENERATED}/MpcVideoRenderer.rc" "${MPCVR_RC_CONTENTS}")

file(READ "${MPCVR_SOURCE}/res/MpcVideoRenderer.rc2" MPCVR_RC2_CONTENTS)
string(REPLACE "..\\\\_bin\\\\shaders\\\\" "${MPCVR_SHADER_RC_DIR}\\\\" MPCVR_RC2_CONTENTS "${MPCVR_RC2_CONTENTS}")
string(REPLACE "res\\\\dither32x32float16.bin" "${MPCVR_DITHER_PATH}" MPCVR_RC2_CONTENTS "${MPCVR_RC2_CONTENTS}")
string(REPLACE "..\\\\Shaders\\\\convert\\\\" "${MPCVR_HLSL_DIR}\\\\" MPCVR_RC2_CONTENTS "${MPCVR_RC2_CONTENTS}")
string(REPLACE "#include \"../../Include/Version.h\"" "#include \"${MPCVR_VERSION_PATH}\"" MPCVR_RC2_CONTENTS "${MPCVR_RC2_CONTENTS}")
file(WRITE "${MPCVR_GENERATED}/MpcVideoRenderer.rc2" "${MPCVR_RC2_CONTENTS}")

set(MPCVR_BASECLASSES_DIR "${MPCVR_ROOT}/external/BaseClasses")
if(NOT EXISTS "${MPCVR_BASECLASSES_DIR}/streams.h")
    message(FATAL_ERROR "external/BaseClasses is missing. Run git submodule update --init --recursive.")
endif()

# MSVC accepts CDisp::CDisp(pp) as a second constructor call. clang-cl does not.
file(READ "${MPCVR_BASECLASSES_DIR}/wxdebug.cpp" MPCVR_WXDEBUG_CONTENTS)
string(REPLACE
    "        CDisp::CDisp(pp);"
    "        CDisp disp(pp);\n        m_pString = disp.m_pString;\n        disp.m_pString = disp.m_String;"
    MPCVR_WXDEBUG_CONTENTS "${MPCVR_WXDEBUG_CONTENTS}")
file(WRITE "${MPCVR_GENERATED}/wxdebug.cpp" "${MPCVR_WXDEBUG_CONTENTS}")
set(MPCVR_MINHOOK_DIR "${MPCVR_ROOT}/external/minhook")
if(NOT EXISTS "${MPCVR_MINHOOK_DIR}/include/MinHook.h")
    message(FATAL_ERROR "external/minhook is missing. Run git submodule update --init --recursive.")
endif()

add_library(BaseClasses STATIC
    "${MPCVR_BASECLASSES_DIR}/amextra.cpp"
    "${MPCVR_BASECLASSES_DIR}/amfilter.cpp"
    "${MPCVR_BASECLASSES_DIR}/amvideo.cpp"
    "${MPCVR_BASECLASSES_DIR}/arithutil.cpp"
    "${MPCVR_BASECLASSES_DIR}/combase.cpp"
    "${MPCVR_BASECLASSES_DIR}/cprop.cpp"
    "${MPCVR_BASECLASSES_DIR}/ctlutil.cpp"
    "${MPCVR_BASECLASSES_DIR}/ddmm.cpp"
    "${MPCVR_BASECLASSES_DIR}/dllentry.cpp"
    "${MPCVR_BASECLASSES_DIR}/dllsetup.cpp"
    "${MPCVR_BASECLASSES_DIR}/guidutil.cpp"
    "${MPCVR_BASECLASSES_DIR}/mtype.cpp"
    "${MPCVR_BASECLASSES_DIR}/outputq.cpp"
    "${MPCVR_BASECLASSES_DIR}/perflog.cpp"
    "${MPCVR_BASECLASSES_DIR}/pstream.cpp"
    "${MPCVR_BASECLASSES_DIR}/pullpin.cpp"
    "${MPCVR_BASECLASSES_DIR}/refclock.cpp"
    "${MPCVR_BASECLASSES_DIR}/renbase.cpp"
    "${MPCVR_BASECLASSES_DIR}/schedule.cpp"
    "${MPCVR_BASECLASSES_DIR}/seekpt.cpp"
    "${MPCVR_BASECLASSES_DIR}/source.cpp"
    "${MPCVR_BASECLASSES_DIR}/stdafx.cpp"
    "${MPCVR_BASECLASSES_DIR}/strmctl.cpp"
    "${MPCVR_BASECLASSES_DIR}/sysclock.cpp"
    "${MPCVR_BASECLASSES_DIR}/transfrm.cpp"
    "${MPCVR_BASECLASSES_DIR}/transip.cpp"
    "${MPCVR_BASECLASSES_DIR}/videoctl.cpp"
    "${MPCVR_BASECLASSES_DIR}/vtrans.cpp"
    "${MPCVR_BASECLASSES_DIR}/winctrl.cpp"
    "${MPCVR_BASECLASSES_DIR}/winutil.cpp"
    "${MPCVR_GENERATED}/wxdebug.cpp"
    "${MPCVR_BASECLASSES_DIR}/wxlist.cpp"
    "${MPCVR_BASECLASSES_DIR}/wxutil.cpp")
target_include_directories(BaseClasses PUBLIC "${MPCVR_BASECLASSES_DIR}")
target_compile_definitions(BaseClasses PRIVATE
    _LIB UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_WARNINGS _WIN32_WINNT=0x0601 WINVER=0x0601
    WINDOWS _WINDOWS)
target_compile_options(BaseClasses PRIVATE
    /utf-8 /W3 /EHsc /std:c++latest /wd4244 /wd4838 /wd4100 /wd4201)
target_precompile_headers(BaseClasses PRIVATE "${MPCVR_BASECLASSES_DIR}/streams.h")
target_link_libraries(BaseClasses PUBLIC strmiids winmm)

add_library(minhook STATIC
    "${MPCVR_MINHOOK_DIR}/src/buffer.c"
    "${MPCVR_MINHOOK_DIR}/src/hook.c"
    "${MPCVR_MINHOOK_DIR}/src/trampoline.c"
    "${MPCVR_MINHOOK_DIR}/src/hde/hde32.c"
    "${MPCVR_MINHOOK_DIR}/src/hde/hde64.c")
target_include_directories(minhook PUBLIC "${MPCVR_MINHOOK_DIR}/include")
target_compile_definitions(minhook PRIVATE _LIB UNICODE _UNICODE)
target_compile_options(minhook PRIVATE /utf-8 /W3 /std:clatest)

set(MPCVR_SOURCES
    "${MPCVR_SOURCE}/csputils.cpp"
    "${MPCVR_SOURCE}/CustomAllocator.cpp"
    "${MPCVR_SOURCE}/D3D11VP.cpp"
    "${MPCVR_SOURCE}/D3DUtil/D3D11Font.cpp"
    "${MPCVR_SOURCE}/D3DUtil/D3D11Geometry.cpp"
    "${MPCVR_SOURCE}/D3DUtil/D3D9Font.cpp"
    "${MPCVR_SOURCE}/D3DUtil/D3D9Geometry.cpp"
    "${MPCVR_SOURCE}/DisplayConfig.cpp"
    "${MPCVR_SOURCE}/dllmain.cpp"
    "${MPCVR_SOURCE}/DX11Helper.cpp"
    "${MPCVR_SOURCE}/DX11VideoProcessor.cpp"
    "${MPCVR_SOURCE}/DX9Helper.cpp"
    "${MPCVR_SOURCE}/DX9VideoProcessor.cpp"
    "${MPCVR_SOURCE}/DXVA2VP.cpp"
    "${MPCVR_SOURCE}/Helper.cpp"
    "${MPCVR_SOURCE}/MediaSampleSideData.cpp"
    "${MPCVR_SOURCE}/PropPage.cpp"
    "${MPCVR_SOURCE}/renbase2.cpp"
    "${MPCVR_SOURCE}/Shaders.cpp"
    "${MPCVR_SOURCE}/stdafx.cpp"
    "${MPCVR_SOURCE}/SubPic/DX11SubPic.cpp"
    "${MPCVR_SOURCE}/SubPic/DX9SubPic.cpp"
    "${MPCVR_SOURCE}/SubPic/SubPicImpl.cpp"
    "${MPCVR_SOURCE}/SubPic/SubPicQueueImpl.cpp"
    "${MPCVR_SOURCE}/SubPic/XySubPicProvider.cpp"
    "${MPCVR_SOURCE}/SubPic/XySubPicQueueImpl.cpp"
    "${MPCVR_SOURCE}/Times.cpp"
    "${MPCVR_SOURCE}/Utils/CPUInfo.cpp"
    "${MPCVR_SOURCE}/Utils/StringUtil.cpp"
    "${MPCVR_SOURCE}/Utils/Util.cpp"
    "${MPCVR_SOURCE}/VideoProcessor.cpp"
    "${MPCVR_SOURCE}/VideoRenderer.cpp"
    "${MPCVR_SOURCE}/VideoRendererInputPin.cpp"
    "${MPCVR_GENERATED}/MpcVideoRenderer.rc")

add_library(MpcVideoRenderer SHARED ${MPCVR_SOURCES} "${MPCVR_SOURCE}/MpcVideoRenderer.def")
add_dependencies(MpcVideoRenderer mpcvr_shaders mpcvr_revision)
set_source_files_properties("${MPCVR_GENERATED}/MpcVideoRenderer.rc" PROPERTIES
    OBJECT_DEPENDS "${MPCVR_SHADER_OUTPUTS}")
set_property(SOURCE "${MPCVR_GENERATED}/MpcVideoRenderer.rc" APPEND PROPERTY
    INCLUDE_DIRECTORIES "${MPCVR_SOURCE}" "${MPCVR_ROOT}/Include" "${MPCVR_GENERATED}")

target_include_directories(MpcVideoRenderer PRIVATE
    "${MPCVR_SOURCE}"
    "${MPCVR_ROOT}/Include"
    "${MPCVR_BASECLASSES_DIR}"
    "${MPCVR_MINHOOK_DIR}/include")
target_compile_definitions(MpcVideoRenderer PRIVATE
    _WINDOWS WINDOWS WINVER=0x0601 _WIN32_WINNT=0x0601 _USRDLL
    __STDC_CONSTANT_MACROS NOMINMAX UNICODE _UNICODE
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    $<$<NOT:$<CONFIG:Debug>>:_CRT_SECURE_NO_WARNINGS>
    $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},4>:WIN32>
    $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},8>:_WIN64>
    $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},8>:WIN64>)
target_compile_options(MpcVideoRenderer PRIVATE
    /utf-8 /W3 /EHsc /std:c++latest /Zc:__cplusplus
    /wd4244 /wd4838
    $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},8>:/wd4267>
    $<$<CONFIG:Release>:/O2>
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/GL>
    $<$<CONFIG:Release>:/Oi>)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(MpcVideoRenderer PRIVATE
        /clang:-Wno-microsoft-exception-spec
        /clang:-Wno-reorder-ctor
        /clang:-Wno-microsoft-extra-qualification
        /clang:-Wno-overloaded-virtual
        /clang:-Wno-nonportable-include-path
        /clang:-Wno-logical-op-parentheses
        /clang:-Wno-deprecated-declarations
        /clang:-Wno-writable-strings
        /clang:-Wno-microsoft-goto
        /clang:-Wno-missing-braces
        /clang:-Wno-unused-variable
        /clang:-Wno-unused-but-set-variable
        /clang:-Wno-unused-function
        /clang:-Wno-unused-private-field
        /clang:-Wno-switch
        /clang:-Wno-parentheses
        /clang:-Wno-sometimes-uninitialized
        /clang:-Wno-unknown-pragmas
        /clang:-Wno-ignored-attributes
        /clang:-Wno-c++11-narrowing
        /clang:-Wno-inconsistent-missing-override)
    target_compile_options(BaseClasses PRIVATE
        /clang:-Wno-microsoft-exception-spec
        /clang:-Wno-reorder-ctor
        /clang:-Wno-microsoft-extra-qualification
        /clang:-Wno-overloaded-virtual
        /clang:-Wno-deprecated-declarations
        /clang:-Wno-writable-strings
        /clang:-Wno-microsoft-goto
        /clang:-Wno-unused-variable
        /clang:-Wno-unknown-pragmas
        /clang:-Wno-missing-braces
        /clang:-Wno-logical-op-parentheses
        /clang:-Wno-unused-but-set-variable
        /clang:-Wno-deprecated-volatile
        /clang:-Wno-delete-non-abstract-non-virtual-dtor)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # Helper.cpp uses SSSE3 and SSE4.1 intrinsics behind runtime CPU checks.
    set_source_files_properties("${MPCVR_SOURCE}/Helper.cpp" PROPERTIES
        COMPILE_OPTIONS "/clang:-msse4.1"
        SKIP_PRECOMPILE_HEADERS ON)
endif()
target_precompile_headers(MpcVideoRenderer PRIVATE "${MPCVR_SOURCE}/stdafx.h")
set_target_properties(MpcVideoRenderer PROPERTIES
    OUTPUT_NAME "${MPCVR_OUTPUT_NAME}"
    PREFIX ""
    SUFFIX ".ax"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin/$<CONFIG>"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib/$<CONFIG>"
    PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin/$<CONFIG>")
target_link_options(MpcVideoRenderer PRIVATE
    "/DEF:${MPCVR_SOURCE}/MpcVideoRenderer.def"
    /SUBSYSTEM:WINDOWS
    /DELAYLOAD:d3d9.dll
    /DELAYLOAD:dxva2.dll
    /DELAYLOAD:dxgi.dll
    /DELAYLOAD:d3d11.dll
    $<$<EQUAL:${CMAKE_SIZEOF_VOID_P},4>:/SAFESEH:NO>
    $<$<AND:$<EQUAL:${CMAKE_SIZEOF_VOID_P},4>,$<CONFIG:Release>>:/LARGEADDRESSAWARE>
    $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/LTCG>
    $<$<NOT:$<CONFIG:Debug>>:/OPT:REF>
    $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>
    $<$<NOT:$<CONFIG:Debug>>:/INCREMENTAL:NO>)
target_link_libraries(MpcVideoRenderer PRIVATE
    BaseClasses
    minhook
    delayimp
    strmiids
    winmm
    d3d9
    dxva2
    d2d1
    dwrite
    windowscodecs
    dxgi
    d3d11
    ole32
    oleaut32
    uuid
    user32
    gdi32
    advapi32
    comdlg32
    comctl32)
