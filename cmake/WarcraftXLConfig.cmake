# SPDX-License-Identifier: GPL-3.0-or-later
# find_package(WarcraftXL CONFIG): the target WarcraftXL::sdk and wxl_add_extension, for 64-bit Windows.

get_filename_component(_wxl_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

include("${CMAKE_CURRENT_LIST_DIR}/WarcraftXLExtension.cmake")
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
endif()

foreach(_wxl_c IN LISTS WarcraftXL_FIND_COMPONENTS)
    if(_wxl_c MATCHES "^sdk$")
        set(WarcraftXL_${_wxl_c}_FOUND TRUE)
    else()
        set(WarcraftXL_${_wxl_c}_FOUND FALSE)
        if(WarcraftXL_FIND_REQUIRED_${_wxl_c})
            set(WarcraftXL_FOUND FALSE)
            set(WarcraftXL_NOT_FOUND_MESSAGE "unknown component '${_wxl_c}' (sdk)")
        endif()
    endif()
endforeach()
unset(_wxl_c)

set(WarcraftXL_SDK_VERSION "${_wxl_major}.${_wxl_minor}")
unset(_wxl_prefix)
unset(_wxl_major)
unset(_wxl_minor)
