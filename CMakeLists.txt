# SPDX-License-Identifier: GPL-3.0-or-later
# The WarcraftXL SDK: the targets an extension builds against, its tests and the installed package.

cmake_minimum_required(VERSION 3.20)

include("${CMAKE_CURRENT_LIST_DIR}/cmake/WarcraftXLExtension.cmake")
wxl_read_sdk_version("${CMAKE_CURRENT_LIST_DIR}/include/wxl/abi/Version.h" WXL_SDK_MAJOR WXL_SDK_MINOR)
set(WXL_SDK_PATCH 0 CACHE STRING "Patch number of the package version (a release's build number)")

project(wxl-sdk VERSION ${WXL_SDK_MAJOR}.${WXL_SDK_MINOR}.${WXL_SDK_PATCH} LANGUAGES CXX C)
set_property(GLOBAL PROPERTY WXL_SDK_VERSION "${WXL_SDK_MAJOR}.${WXL_SDK_MINOR}")

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(wxl_sdk_top_level ON)
else()
    set(wxl_sdk_top_level OFF)
endif()
option(WXL_SDK_TESTS "Build the SDK's tests" ${wxl_sdk_top_level})

# The target: 64-bit Windows alone.
wxl_target_arch(WXL_ARCH)
if(NOT WXL_ARCH)
    message(FATAL_ERROR "wxl-sdk targets 64-bit Windows alone: configure with cmake/toolchain/mingw-x86_64.cmake "
                        "(CMAKE_TOOLCHAIN_FILE).")
endif()

# --- the target: one include root ---
add_library(wxl_sdk INTERFACE)
target_include_directories(wxl_sdk INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(wxl_sdk INTERFACE cxx_std_20)
wxl_compile_options(WXL_COMPILE_OPTIONS)
target_compile_options(wxl_sdk INTERFACE ${WXL_COMPILE_OPTIONS})
wxl_link_options(WXL_LINK_OPTIONS)
target_link_options(wxl_sdk INTERFACE ${WXL_LINK_OPTIONS})
wxl_log_definitions(WXL_LOG_DEFINITIONS)
target_compile_definitions(wxl_sdk INTERFACE ${WXL_LOG_DEFINITIONS})
add_library(WarcraftXL::sdk ALIAS wxl_sdk)

# --- the package --------------------------------------------------------------------------------
if(wxl_sdk_top_level)
    include(CMakePackageConfigHelpers)
    write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/WarcraftXLConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT)

    install(DIRECTORY include/ DESTINATION include)
    install(DIRECTORY tools/settings tools/fake-host tools/abi DESTINATION lib/cmake/WarcraftXL)
    install(DIRECTORY cmake/toolchain DESTINATION lib/cmake/WarcraftXL)
    install(FILES cmake/WarcraftXLConfig.cmake cmake/WarcraftXLExtension.cmake cmake/WarcraftXLTests.cmake
                  cmake/WarcraftXLNativePrograms.cmake
                  "${CMAKE_CURRENT_BINARY_DIR}/WarcraftXLConfigVersion.cmake"
            DESTINATION lib/cmake/WarcraftXL)
    install(DIRECTORY examples DESTINATION share/doc/wxl-sdk)
    install(FILES README.md LICENSE COPYING NOTICE DESTINATION share/doc/wxl-sdk)
endif()

if(WXL_SDK_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
