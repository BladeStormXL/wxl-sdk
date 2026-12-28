# SPDX-License-Identifier: GPL-3.0-or-later
# ctest: the headers, the checks against the fake core, the package and its examples, the offsets.

set(wxl_test_defs WXL_EXTENSION WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
include_directories("${PROJECT_SOURCE_DIR}/tools/fake-host")

# What the checks link: the game bindings in x86, the SDK alone in x64, which has no client address.
if(WXL_ARCH STREQUAL "x86")
    set(wxl_game wxl_game)
else()
    set(wxl_game wxl_sdk)
endif()

# --- every public header of the target compiles on its own; an x86-only one says so in its #error ---
file(GLOB_RECURSE wxl_headers RELATIVE "${PROJECT_SOURCE_DIR}" CONFIGURE_DEPENDS
     "${PROJECT_SOURCE_DIR}/include/wxl/*.h" "${PROJECT_SOURCE_DIR}/include/wxl/*.hpp")
set(wxl_header_tus "")
set(wxl_x86_only_headers "")
foreach(header IN LISTS wxl_headers)
    string(REGEX REPLACE "^.*include/" "" inc "${header}")
    if(NOT WXL_ARCH STREQUAL "x86")
        # Read again when the header changes: which list it joins is in its text.
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${header}")
        file(STRINGS "${PROJECT_SOURCE_DIR}/${header}" marker REGEX "^#error \".* is x86 only: " LIMIT_COUNT 1)
        if(marker)
            list(APPEND wxl_x86_only_headers "${inc}")
            continue()
        endif()
    endif()
    string(MAKE_C_IDENTIFIER "${inc}" id)
    set(tu "${CMAKE_CURRENT_BINARY_DIR}/headers/${id}.cpp")
    file(CONFIGURE OUTPUT "${tu}" CONTENT "#include \"${inc}\"\n#include \"${inc}\"\n")
    list(APPEND wxl_header_tus "${tu}")
    if(header MATCHES "\\.h$")
        set(tu "${CMAKE_CURRENT_BINARY_DIR}/headers/${id}.c")
        file(CONFIGURE OUTPUT "${tu}" CONTENT "#include \"${inc}\"\n")
        list(APPEND wxl_header_tus "${tu}")
    endif()
endforeach()
add_library(wxl-sdk-headers OBJECT ${wxl_header_tus})
target_link_libraries(wxl-sdk-headers PRIVATE ${wxl_game})
target_compile_definitions(wxl-sdk-headers PRIVATE ${wxl_test_defs})
add_test(NAME headers COMMAND ${CMAKE_COMMAND} --build "${PROJECT_BINARY_DIR}" --target wxl-sdk-headers)

# In a build that is not x86, each x86-only header stops the compiler with its own #error, and with nothing else.
if(NOT WXL_ARCH STREQUAL "x86")
    list(JOIN wxl_x86_only_headers "\n" wxl_x86_only_list)
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/x86-only/headers.txt" CONTENT "${wxl_x86_only_list}\n")
    set(wxl_x86_only_target "")
    if(CMAKE_CXX_COMPILER_TARGET)
        set(wxl_x86_only_target "--target=${CMAKE_CXX_COMPILER_TARGET}")
    endif()
    add_test(NAME x86-only-headers
             COMMAND ${CMAKE_COMMAND} "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DTARGET_FLAG=${wxl_x86_only_target}"
                     "-DINCLUDE=${PROJECT_SOURCE_DIR}/include" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/x86-only"
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/X86OnlyHeaders.cmake")
    # A transform is the 32-bit client's: a call of Storage::AddTransform does not compile.
    add_test(NAME storage-no-transform
             COMMAND ${CMAKE_COMMAND} "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DTARGET_FLAG=${wxl_x86_only_target}"
                     "-DINCLUDE=${PROJECT_SOURCE_DIR}/include" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/x86-only"
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/StorageNoTransform.cmake")
endif()

# --- the checks: Windows executables against the fake core (tools/fake-host/FakeCore.hpp) -----------------
function(wxl_add_check name source link)
    add_executable(wxl-${name} ${source})
    target_link_libraries(wxl-${name} PRIVATE ${link})
    target_compile_definitions(wxl-${name} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
    add_test(NAME ${name} COMMAND wxl-${name})
endfunction()

wxl_add_check(formats-check "FormatsCheck.cpp;FormatsCheckUnit.cpp;FormatsCheckModels.cpp" wxl_sdk)
wxl_add_check(lod-blend-check LodBlendCheck.cpp wxl_sdk)
wxl_add_check(gx-ground-check GxGroundCheck.cpp wxl_sdk)
wxl_add_check(gx-building-check GxBuildingCheck.cpp wxl_sdk)
wxl_add_check(gx-lamps-check GxLampsCheck.cpp wxl_sdk)
wxl_add_check(gx-model-check GxModelCheck.cpp wxl_sdk)
wxl_add_check(place-light-check PlaceLightCheck.cpp wxl_sdk)
wxl_add_check(extension-check ExtensionCheck.cpp ${wxl_game})
wxl_add_check(export-fault-check ExportFaultCheck.cpp ${wxl_game})
# The log as this build has it, what the build type or the option WXL_LOG_VERBOSE says, then with each value.
if("${WXL_LOG_VERBOSE}" STREQUAL "")
    set(wxl_log_expected "$<IF:$<CONFIG:Release,RelWithDebInfo,MinSizeRel>,0,1>")
elseif(WXL_LOG_VERBOSE)
    set(wxl_log_expected 1)
else()
    set(wxl_log_expected 0)
endif()
wxl_add_check(log-check LogCheck.cpp wxl_sdk)
target_compile_definitions(wxl-log-check PRIVATE "LOG_EXPECTED=${wxl_log_expected}")
wxl_add_check(log-check-verbose LogCheck.cpp wxl_sdk)
target_compile_definitions(wxl-log-check-verbose PRIVATE LOG_FORCED=1)
wxl_add_check(log-check-errors LogCheck.cpp wxl_sdk)
target_compile_definitions(wxl-log-check-errors PRIVATE LOG_FORCED=0)
wxl_add_check(seh-check SehCheck.cpp wxl_sdk)
wxl_add_check(settings-check SettingsCheck.cpp ${wxl_game})
wxl_add_check(interface-check InterfaceCheck.cpp wxl_sdk)
wxl_add_check(lua-values-check LuaValuesCheck.cpp wxl_sdk)
wxl_add_check(script-check ScriptCheck.cpp wxl_sdk)
wxl_add_check(xml-check XmlCheck.cpp wxl_sdk)
wxl_add_check(files-check FilesCheck.cpp wxl_sdk)
wxl_add_check(dbc-check DbcCheck.cpp wxl_sdk)
wxl_add_check(drawing-check DrawingCheck.cpp wxl_sdk)
wxl_add_check(characters-check CharactersCheck.cpp wxl_sdk)
wxl_add_check(variables-check VariablesCheck.cpp wxl_sdk)
wxl_add_check(spells-check SpellsCheck.cpp wxl_sdk)
wxl_add_check(items-check ItemsCheck.cpp wxl_sdk)
wxl_add_check(held-sounds-check HeldSoundsCheck.cpp wxl_sdk)
wxl_add_check(addons-check AddonsCheck.cpp wxl_sdk)
wxl_add_check(stages-check StagesCheck.cpp wxl_sdk)
wxl_add_check(amounts-check AmountsCheck.cpp wxl_sdk)
# The world of entities is a 64-bit client's.
if(WXL_ARCH STREQUAL "x64")
    wxl_add_check(ecs-check EcsCheck.cpp wxl_sdk)
endif()
# Hooks, interceptors, the object model, the coroutines that watch it and the client's own calls: x86 only.
if(WXL_ARCH STREQUAL "x86")
    wxl_add_check(objects-check ObjectsCheck.cpp wxl_game)
    wxl_add_check(intercept-check InterceptCheck.cpp wxl_sdk)
    wxl_add_check(unload-order-check UnloadOrderCheck.cpp wxl_sdk)
    wxl_add_check(task-check TaskCheck.cpp wxl_game)
    wxl_add_check(task-unload-check TaskUnloadCheck.cpp wxl_game)
    wxl_add_check(hot-path-check HotPathCheck.cpp wxl_game)
    # A block that calls declares what the call loses. At -O2 whatever the build type: that is where the compiler
    # keeps values in registers over an inlined block.
    wxl_add_check(asm-call-check AsmCallCheck.cpp wxl_game)
    target_compile_options(wxl-asm-call-check PRIVATE -O2)
endif()
target_include_directories(wxl-settings-check PRIVATE "${PROJECT_SOURCE_DIR}/examples/settings/src")

# The settings tool: the committed header is what it writes, for the host and for the build's target, and
# a broken header is refused.
find_program(WXL_LUAJIT NAMES luajit luajit-2.1)
_wxl_find_libclang(wxl_libclang)
if(WXL_LUAJIT AND wxl_libclang)
    _wxl_settings_target_args(wxl_settings_target_args)
    add_test(NAME settings-tool
             COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/settings/settings.lua" --check -q
                     --libclang "${wxl_libclang}"
                     "${PROJECT_SOURCE_DIR}/examples/settings/src/GreeterSettings.hpp")
    add_test(NAME settings-tool-target
             COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/settings/settings.lua" --check -q
                     --libclang "${wxl_libclang}" ${wxl_settings_target_args}
                     "${PROJECT_SOURCE_DIR}/examples/settings/src/GreeterSettings.hpp")
    add_test(NAME settings-tool-refuses
             COMMAND "${WXL_LUAJIT}" "${PROJECT_SOURCE_DIR}/tools/settings/settings.lua" --check -q
                     --libclang "${wxl_libclang}" "${CMAKE_CURRENT_SOURCE_DIR}/settings/Broken.hpp")
    set_tests_properties(settings-tool-refuses PROPERTIES WILL_FAIL TRUE)
endif()

# --- the example, out of tree, against the installed package ----------------------------------
set(prefix "${CMAKE_CURRENT_BINARY_DIR}/package")
set(hello "${CMAKE_CURRENT_BINARY_DIR}/hello")
set(hello_args -S "${PROJECT_SOURCE_DIR}/examples" -B "${hello}" -G "${CMAKE_GENERATOR}"
               "-DCMAKE_PREFIX_PATH=${prefix}" "-DCMAKE_BUILD_TYPE=$<CONFIG>")
if(NOT "${WXL_LOG_VERBOSE}" STREQUAL "")
    list(APPEND hello_args "-DWXL_LOG_VERBOSE=${WXL_LOG_VERBOSE}")
endif()
if(CMAKE_TOOLCHAIN_FILE)
    list(APPEND hello_args "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
endif()
if(CMAKE_GENERATOR_PLATFORM)
    list(APPEND hello_args -A "${CMAKE_GENERATOR_PLATFORM}")
endif()
if(CMAKE_CROSSCOMPILING_EMULATOR)
    list(APPEND hello_args "-DCMAKE_CROSSCOMPILING_EMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}")
endif()

add_test(NAME package-install
         COMMAND ${CMAKE_COMMAND} --install "${PROJECT_BINARY_DIR}" --prefix "${prefix}" --config $<CONFIG>)
add_test(NAME example-configure COMMAND ${CMAKE_COMMAND} ${hello_args})
add_test(NAME example-build COMMAND ${CMAKE_COMMAND} --build "${hello}" --config $<CONFIG>)
set_tests_properties(package-install PROPERTIES FIXTURES_SETUP sdk_package)
set_tests_properties(example-configure PROPERTIES FIXTURES_REQUIRED sdk_package FIXTURES_SETUP hello_configured)
set_tests_properties(example-build PROPERTIES FIXTURES_REQUIRED hello_configured FIXTURES_SETUP hello_built)

# A package that asks for another major is refused by find_package.
add_test(NAME package-version
         COMMAND ${CMAKE_COMMAND} "-DPREFIX=${prefix}" -P "${CMAKE_CURRENT_SOURCE_DIR}/PackageVersion.cmake")
set_tests_properties(package-version PROPERTIES FIXTURES_REQUIRED sdk_package)

# --- the examples loaded by the installed fake host (wxl_add_load_test) -------------------------
add_test(NAME examples-load COMMAND ${CMAKE_CTEST_COMMAND} --test-dir "${hello}" -C $<CONFIG> --output-on-failure)
set_tests_properties(examples-load PROPERTIES FIXTURES_REQUIRED hello_built)

# --- the code the docs quote is the examples' code; the docs are a separate folder, wxl_docs/sdk ---
set(wxl_docs_default "")
if(IS_DIRECTORY "${PROJECT_SOURCE_DIR}/../wxl_docs/sdk")
    set(wxl_docs_default "${PROJECT_SOURCE_DIR}/../wxl_docs/sdk")
endif()
set(WXL_DOCS_DIR "${wxl_docs_default}" CACHE PATH "The SDK documentation folder (wxl_docs/sdk), for the docs-quotes test")
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND AND NOT "${WXL_DOCS_DIR}" STREQUAL "" AND IS_DIRECTORY "${WXL_DOCS_DIR}")
    add_test(NAME docs-quotes COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_doc_quotes.py"
                                       "${PROJECT_SOURCE_DIR}" "${WXL_DOCS_DIR}")
endif()

# --- the generated offsets: what the atlas gives, every address verified against Wow.exe ---------
set(WXL_ATLAS_DIR "${PROJECT_SOURCE_DIR}/../atlas" CACHE PATH "The atlas checkout the offsets are generated from")
if(NOT WXL_ARCH STREQUAL "x86")
    # The offsets are the 32-bit client's: the x86 build checks them.
elseif(WXL_LUAJIT AND EXISTS "${WXL_ATLAS_DIR}/lib/atlas/load.lua")
    add_test(NAME offsets-generated
             COMMAND ${WXL_LUAJIT} "${PROJECT_SOURCE_DIR}/tools/offsets/gen.lua" --atlas "${WXL_ATLAS_DIR}" --check)
    # Reads Wow.exe from $WXL_WOW_EXE; skipped without one.
    add_test(NAME offsets-verified
             COMMAND ${WXL_LUAJIT} "${PROJECT_SOURCE_DIR}/tools/offsets/check_verified.lua" --atlas "${WXL_ATLAS_DIR}")
    set_tests_properties(offsets-verified PROPERTIES SKIP_RETURN_CODE 77)
else()
    message(STATUS "wxl-sdk: no luajit or no atlas at ${WXL_ATLAS_DIR}: the offsets tests are not added")
endif()

# --- the API reference, generated into the build tree, then checked for what it must list --------
find_program(WXL_PYTHON3 NAMES python3 python)
if(WXL_PYTHON3)
    add_test(NAME docgen
             COMMAND "${WXL_PYTHON3}" "${CMAKE_CURRENT_SOURCE_DIR}/check_docgen.py"
                     "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/docs-site")
endif()

# --- the C ABI: struct layouts, status codes, versions, enumerators and event rows, held to the target's lock ---
if(WXL_ARCH STREQUAL "x86")
    set(wxl_abi_lock "${PROJECT_SOURCE_DIR}/abi.lock")
else()
    set(wxl_abi_lock "${PROJECT_SOURCE_DIR}/abi-${WXL_ARCH}.lock")
endif()
file(GLOB abi_headers RELATIVE "${PROJECT_SOURCE_DIR}/include" CONFIGURE_DEPENDS
     "${PROJECT_SOURCE_DIR}/include/wxl/abi/*.h" "${PROJECT_SOURCE_DIR}/include/wxl/db2/*.h"
     "${PROJECT_SOURCE_DIR}/include/wxl/events/*.hpp")
# The world of entities is a 64-bit host's: its header declares nothing in x86, and the x86 lock does not hold it.
if(WXL_ARCH STREQUAL "x86")
    list(FILTER abi_headers EXCLUDE REGEX "wxl/abi/Ecs\\.h$")
endif()
wxl_add_abi_lock(abi-lock
    LOCK "${wxl_abi_lock}"
    INCLUDE "${PROJECT_SOURCE_DIR}/include"
    HEADERS ${abi_headers}
    EVENTS "${PROJECT_SOURCE_DIR}/include/wxl/events/Events.def"
    MAJOR WXL_SDK_VERSION_MAJOR WXL_API_VERSION
    MINOR WXL_SDK_VERSION_MINOR)
if(WXL_LUAJIT)
    add_test(NAME abi-rules COMMAND "${WXL_LUAJIT}" "${CMAKE_CURRENT_SOURCE_DIR}/check_abi_rules.lua" "${PROJECT_SOURCE_DIR}")
endif()
# The stock image is the 32-bit client's.
if(WXL_ARCH STREQUAL "x86")
    add_subdirectory(native)
endif()
