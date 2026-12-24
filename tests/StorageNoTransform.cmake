# SPDX-License-Identifier: GPL-3.0-or-later
# cmake -DCOMPILER=<clang++> -DTARGET_FLAG=<--target=...> -DINCLUDE=<include dir> -DWORK=<dir> -P StorageNoTransform.cmake:
# for a target that is not x86, a file that adds a redirect and a provider through wxl/Storage.hpp compiles, and the
# same file with a call of Storage::AddTransform stops the compiler on that name.

set(common [[
#include "wxl/Storage.hpp"
#include <span>
void Use(wxl::Storage& storage)
{
    storage.AddRedirect([](const char*, std::span<char>) { return false; });
    storage.AddProvider([](const char*, wxl::ByteSink&) { return false; });
]])
set(transform [[
    storage.AddTransform(".blp", [](const char*, std::span<const uint8_t>, wxl::ByteSink&) { return false; });
]])
file(WRITE "${WORK}/without_transform.cpp" "${common}}\n")
file(WRITE "${WORK}/with_transform.cpp" "${common}${transform}}\n")

set(compile "${COMPILER}" ${TARGET_FLAG} -std=c++20 -fms-extensions -fsyntax-only "-I${INCLUDE}")

execute_process(COMMAND ${compile} "${WORK}/without_transform.cpp"
                RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "a redirect and a provider do not compile:\n${output}")
endif()

execute_process(COMMAND ${compile} "${WORK}/with_transform.cpp"
                RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(status EQUAL 0)
    message(FATAL_ERROR "a call of Storage::AddTransform compiled for a target that is not x86")
endif()
string(FIND "${output}" "no member named 'AddTransform'" at)
if(at EQUAL -1)
    message(FATAL_ERROR "the call of Storage::AddTransform did not stop on its name:\n${output}")
endif()
message(STATUS "Storage::AddTransform does not exist for this target")
