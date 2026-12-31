# Configures and builds the four Release variants:
#   MSVC  x86, MSVC  x64, ClangCL x86, ClangCL x64
# The inner project is this same source tree with MPCVR_BUILD_ALL left OFF.

find_program(MPCVR_VSWHERE vswhere
    PATHS
        "$ENV{ProgramFiles\(x86\)}/Microsoft Visual Studio/Installer"
        "$ENV{ProgramFiles}/Microsoft Visual Studio/Installer")
if(NOT MPCVR_VSWHERE)
    message(FATAL_ERROR "vswhere.exe was not found. Install Visual Studio with the MSVC x86/x64 toolset.")
endif()

execute_process(
    COMMAND "${MPCVR_VSWHERE}" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64
            -property installationVersion
    OUTPUT_VARIABLE MPCVR_VS_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE MPCVR_VS_RESULT)
if(NOT MPCVR_VS_RESULT EQUAL 0 OR MPCVR_VS_VERSION STREQUAL "")
    message(FATAL_ERROR "Visual Studio with the MSVC x86 and x64 toolsets was not found.")
endif()
string(REGEX MATCH "^[0-9]+" MPCVR_VS_MAJOR "${MPCVR_VS_VERSION}")

execute_process(COMMAND "${CMAKE_COMMAND}" --help OUTPUT_VARIABLE MPCVR_CMAKE_HELP)
string(REGEX MATCH "Visual Studio ${MPCVR_VS_MAJOR} [0-9]+" MPCVR_VS_GENERATOR "${MPCVR_CMAKE_HELP}")
if(NOT MPCVR_VS_GENERATOR)
    message(FATAL_ERROR
        "CMake has no Visual Studio ${MPCVR_VS_MAJOR} generator. "
        "Install a CMake build that knows this Visual Studio version.")
endif()

execute_process(
    COMMAND "${MPCVR_VSWHERE}" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang
            -property installationPath
    OUTPUT_VARIABLE MPCVR_CLANG_VS
    OUTPUT_STRIP_TRAILING_WHITESPACE)
if(MPCVR_CLANG_VS STREQUAL "")
    message(FATAL_ERROR
        "The Visual Studio C++ Clang tools are not installed. "
        "Install the \"C++ Clang tools for Windows\" component (toolset ClangCL).")
endif()

message(STATUS "MPC Video Renderer matrix generator: ${MPCVR_VS_GENERATOR}")

if(POLICY CMP0225)
    cmake_policy(SET CMP0225 NEW)
endif()
include(ExternalProject)

function(mpcvr_add_variant target_name platform toolset)
    set(generator_args
        SOURCE_DIR "${CMAKE_SOURCE_DIR}"
        BINARY_DIR "${CMAKE_BINARY_DIR}/${target_name}"
        CMAKE_GENERATOR "${MPCVR_VS_GENERATOR}"
        CMAKE_GENERATOR_PLATFORM "${platform}")
    if(NOT toolset STREQUAL "")
        list(APPEND generator_args CMAKE_GENERATOR_TOOLSET "${toolset}")
    endif()

    ExternalProject_Add(${target_name}
        ${generator_args}
        CMAKE_ARGS
            -DMPCVR_BUILD_ALL=OFF
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --parallel
        INSTALL_COMMAND ""
        BUILD_ALWAYS TRUE
        USES_TERMINAL_CONFIGURE TRUE
        USES_TERMINAL_BUILD TRUE)
endfunction()

mpcvr_add_variant(mpcvr-msvc-x86  Win32 "")
mpcvr_add_variant(mpcvr-msvc-x64  x64   "")
mpcvr_add_variant(mpcvr-clang-x86 Win32 ClangCL)
mpcvr_add_variant(mpcvr-clang-x64 x64   ClangCL)

add_custom_target(mpcvr-all
    DEPENDS mpcvr-msvc-x86 mpcvr-msvc-x64 mpcvr-clang-x86 mpcvr-clang-x64)
