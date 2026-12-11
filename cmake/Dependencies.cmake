include(FetchContent)

FetchContent_Declare(doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.11.tar.gz
        SOURCE_SUBDIR none)
FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        SOURCE_SUBDIR none)
FetchContent_MakeAvailable(doctest nlohmann_json)

add_library(doctest INTERFACE)
target_include_directories(doctest SYSTEM INTERFACE ${doctest_SOURCE_DIR})
target_compile_options(doctest INTERFACE "$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-#warnings>")
target_compile_definitions(doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)

add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json SYSTEM INTERFACE ${nlohmann_json_SOURCE_DIR}/include)

include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)

set(TLOR_ORTOOLS_VERSION 9.15.6755)
option(TLOR_DOWNLOAD_ORTOOLS "Download the prebuilt OR-Tools ${TLOR_ORTOOLS_VERSION} instead of using an installed one" ON)

if(TLOR_DOWNLOAD_ORTOOLS)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        set(tlor_ortools_archive or-tools_amd64_ubuntu-24.04_cpp_v${TLOR_ORTOOLS_VERSION}.tar.gz)
        set(tlor_ortools_sha256 6f389320672cee00b78aacefb2bde33fef0bb988c3b2735573b9fffd1047fbda)
    elseif(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        set(tlor_ortools_archive or-tools_arm64_macOS-26.2_cpp_v${TLOR_ORTOOLS_VERSION}.tar.gz)
        set(tlor_ortools_sha256 de0400a45939a66ee13cd8360c230e830fc5e03a6ed5a8a8b60f58a39e4a67bc)
    elseif(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
        set(tlor_ortools_archive or-tools_x86_64_macOS-26.2_cpp_v${TLOR_ORTOOLS_VERSION}.tar.gz)
        set(tlor_ortools_sha256 d2d36482727520ccaff979eba16f53e6b2cabf40b6fd1126e4d3b34fad2fe851)
    elseif(WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$")
        if(NOT MSVC OR MSVC_VERSION LESS 1930)
            message(FATAL_ERROR "The prebuilt OR-Tools ${TLOR_ORTOOLS_VERSION} is built with Visual Studio 2022 and "
                    "links only with the MSVC of Visual Studio 2022 or newer (found ${CMAKE_CXX_COMPILER_ID} "
                    "${CMAKE_CXX_COMPILER_VERSION}): install OR-Tools and configure with -DTLOR_DOWNLOAD_ORTOOLS=OFF")
        endif()
        set(tlor_ortools_archive or-tools_x64_VisualStudio2022_cpp_v${TLOR_ORTOOLS_VERSION}.zip)
        set(tlor_ortools_sha256 43429c741641c8b495ee77e44ea00f0f4524519495fd2edaf929003aa2b2ea30)
    else()
        message(FATAL_ERROR "No prebuilt OR-Tools ${TLOR_ORTOOLS_VERSION} for ${CMAKE_SYSTEM_NAME} "
                "${CMAKE_SYSTEM_PROCESSOR}: install OR-Tools and configure with -DTLOR_DOWNLOAD_ORTOOLS=OFF")
    endif()
    FetchContent_Declare(ortools
            URL https://github.com/google/or-tools/releases/download/v9.15/${tlor_ortools_archive}
            URL_HASH SHA256=${tlor_ortools_sha256}
            SOURCE_SUBDIR none)
    FetchContent_MakeAvailable(ortools)
    set(tlor_prefix_path ${CMAKE_PREFIX_PATH})
    list(PREPEND CMAKE_PREFIX_PATH ${ortools_SOURCE_DIR})
    find_package(ortools ${TLOR_ORTOOLS_VERSION} EXACT CONFIG REQUIRED NO_DEFAULT_PATH PATHS ${ortools_SOURCE_DIR})
    set(CMAKE_PREFIX_PATH ${tlor_prefix_path})
    if(WIN32)
        file(GLOB TLOR_ORTOOLS_DLLS ${ortools_SOURCE_DIR}/bin/*.dll)
    endif()
else()
    find_package(ortools CONFIG REQUIRED)
endif()
foreach(target IN ITEMS ortools::ortools_math_opt ortools::ortools_math_opt_constraints)
    if(TARGET ${target})
        set_property(TARGET ${target} PROPERTY INTERFACE_SOURCES "")
    endif()
endforeach()
message(STATUS "OR-Tools: ${ortools_VERSION} from ${ortools_DIR}")
