# SPDX-License-Identifier: GPL-3.0-or-later
# ctest: the headers, the checks against the fake core, the package and its examples.

set(wxl_test_defs WXL_EXTENSION WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
include_directories("${PROJECT_SOURCE_DIR}/tools/fake-host")

# --- every public header compiles on its own ---
file(GLOB_RECURSE wxl_headers RELATIVE "${PROJECT_SOURCE_DIR}" CONFIGURE_DEPENDS
     "${PROJECT_SOURCE_DIR}/include/wxl/*.h" "${PROJECT_SOURCE_DIR}/include/wxl/*.hpp")
set(wxl_header_tus "")
foreach(header IN LISTS wxl_headers)
    string(REGEX REPLACE "^.*include/" "" inc "${header}")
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
target_link_libraries(wxl-sdk-headers PRIVATE wxl_sdk)
target_compile_definitions(wxl-sdk-headers PRIVATE ${wxl_test_defs})
add_test(NAME headers COMMAND ${CMAKE_COMMAND} --build "${PROJECT_BINARY_DIR}" --target wxl-sdk-headers)

# A client reads its files as they are: a call of Storage::AddTransform does not compile.
set(wxl_target_flag "")
if(CMAKE_CXX_COMPILER_TARGET)
    set(wxl_target_flag "--target=${CMAKE_CXX_COMPILER_TARGET}")
endif()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/storage-no-transform")
add_test(NAME storage-no-transform
         COMMAND ${CMAKE_COMMAND} "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DTARGET_FLAG=${wxl_target_flag}"
                 "-DINCLUDE=${PROJECT_SOURCE_DIR}/include" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/storage-no-transform"
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/StorageNoTransform.cmake")

# A hook with other arguments or another result than those of the function does not compile, nor one that captures.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/hooks-refused")
add_test(NAME hooks-refused
         COMMAND ${CMAKE_COMMAND} "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DTARGET_FLAG=${wxl_target_flag}"
                 "-DINCLUDE=${PROJECT_SOURCE_DIR}/include" "-DEXAMPLE=${PROJECT_SOURCE_DIR}/examples/hook/src"
                 "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/hooks-refused" -P "${CMAKE_CURRENT_SOURCE_DIR}/HooksRefused.cmake")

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
wxl_add_check(extension-check ExtensionCheck.cpp wxl_sdk)
wxl_add_check(export-fault-check ExportFaultCheck.cpp wxl_sdk)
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
wxl_add_check(settings-check SettingsCheck.cpp wxl_sdk)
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
wxl_add_check(given-spells-check GivenSpellsCheck.cpp wxl_sdk)
wxl_add_check(items-check ItemsCheck.cpp wxl_sdk)
wxl_add_check(held-sounds-check HeldSoundsCheck.cpp wxl_sdk)
wxl_add_check(addons-check AddonsCheck.cpp wxl_sdk)
wxl_add_check(stages-check StagesCheck.cpp wxl_sdk)
wxl_add_check(amounts-check AmountsCheck.cpp wxl_sdk)
wxl_add_check(ecs-check EcsCheck.cpp wxl_sdk)
wxl_add_check(hooks-check HooksCheck.cpp wxl_sdk)
target_include_directories(wxl-hooks-check PRIVATE "${PROJECT_SOURCE_DIR}/examples/hook/src")
wxl_add_check(hot-path-check HotPathCheck.cpp wxl_sdk)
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

# --- the API reference, generated into the build tree, then checked for what it must list --------
find_program(WXL_PYTHON3 NAMES python3 python)
if(WXL_PYTHON3)
    add_test(NAME docgen
             COMMAND "${WXL_PYTHON3}" "${CMAKE_CURRENT_SOURCE_DIR}/check_docgen.py"
                     "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/docs-site")
endif()

# --- the C ABI: struct layouts, status codes, versions, enumerators and event rows, held to the lock ---
file(GLOB abi_headers RELATIVE "${PROJECT_SOURCE_DIR}/include" CONFIGURE_DEPENDS
     "${PROJECT_SOURCE_DIR}/include/wxl/abi/*.h" "${PROJECT_SOURCE_DIR}/include/wxl/db2/*.h"
     "${PROJECT_SOURCE_DIR}/include/wxl/events/*.hpp")
wxl_add_abi_lock(abi-lock
    LOCK "${PROJECT_SOURCE_DIR}/abi.lock"
    INCLUDE "${PROJECT_SOURCE_DIR}/include"
    HEADERS ${abi_headers}
    EVENTS "${PROJECT_SOURCE_DIR}/include/wxl/events/Events.def"
    MAJOR WXL_SDK_VERSION_MAJOR WXL_API_VERSION
    MINOR WXL_SDK_VERSION_MINOR)
if(WXL_LUAJIT)
    add_test(NAME abi-rules COMMAND "${WXL_LUAJIT}" "${CMAKE_CURRENT_SOURCE_DIR}/check_abi_rules.lua" "${PROJECT_SOURCE_DIR}")
endif()
