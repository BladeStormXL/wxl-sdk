# SPDX-License-Identifier: GPL-3.0-or-later
# find_package(WarcraftXL CONFIG): the target sdk, the targets offsets and game in an x86 build, and wxl_add_extension.

get_filename_component(_wxl_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

include("${CMAKE_CURRENT_LIST_DIR}/WarcraftXLExtension.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/WarcraftXLNative.cmake")
wxl_read_sdk_version("${_wxl_prefix}/include/wxl/abi/Version.h" _wxl_major _wxl_minor)
set_property(GLOBAL PROPERTY WXL_SDK_VERSION "${_wxl_major}.${_wxl_minor}")

if(NOT TARGET WarcraftXL::sdk)
    add_library(WarcraftXL::sdk INTERFACE IMPORTED)
    wxl_compile_options(_wxl_options)
    wxl_link_options(_wxl_link)
    wxl_log_definitions(_wxl_log)
    set_target_properties(WarcraftXL::sdk PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${_wxl_prefix}/include"
        INTERFACE_COMPILE_FEATURES cxx_std_20
        INTERFACE_COMPILE_OPTIONS "${_wxl_options}"
        INTERFACE_COMPILE_DEFINITIONS "${_wxl_log}"
        INTERFACE_LINK_OPTIONS "${_wxl_link}")
    unset(_wxl_options)
    unset(_wxl_link)
    unset(_wxl_log)

    # The client's addresses and the bindings on them are the 32-bit client's.
    wxl_target_arch(_wxl_arch)
    if(_wxl_arch STREQUAL "x86")
        add_library(WarcraftXL::offsets INTERFACE IMPORTED)
        set_target_properties(WarcraftXL::offsets PROPERTIES INTERFACE_LINK_LIBRARIES WarcraftXL::sdk)

        add_library(WarcraftXL::game INTERFACE IMPORTED)
        set_target_properties(WarcraftXL::game PROPERTIES INTERFACE_LINK_LIBRARIES WarcraftXL::offsets)
    endif()
    unset(_wxl_arch)
endif()

foreach(_wxl_c IN LISTS WarcraftXL_FIND_COMPONENTS)
    if(_wxl_c MATCHES "^(sdk|offsets|game)$" AND TARGET WarcraftXL::${_wxl_c})
        set(WarcraftXL_${_wxl_c}_FOUND TRUE)
    else()
        set(WarcraftXL_${_wxl_c}_FOUND FALSE)
        if(WarcraftXL_FIND_REQUIRED_${_wxl_c})
            set(WarcraftXL_FOUND FALSE)
            if(_wxl_c MATCHES "^(offsets|game)$")
                set(WarcraftXL_NOT_FOUND_MESSAGE
                    "the component '${_wxl_c}' is x86 only: its addresses are the 32-bit client's")
            else()
                set(WarcraftXL_NOT_FOUND_MESSAGE "unknown component '${_wxl_c}' (sdk, offsets, game)")
            endif()
        endif()
    endif()
endforeach()
unset(_wxl_c)

set(WarcraftXL_SDK_VERSION "${_wxl_major}.${_wxl_minor}")
unset(_wxl_prefix)
unset(_wxl_major)
unset(_wxl_minor)
