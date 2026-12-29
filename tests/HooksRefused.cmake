# SPDX-License-Identifier: GPL-3.0-or-later
# cmake -DCOMPILER=<clang++> -DTARGET_FLAG=<--target=...> -DINCLUDE=<include dir> -DEXAMPLE=<folder of AddOns.hpp> -DWORK=<dir> -P HooksRefused.cmake:
# a hook of the right type compiles, and each wrong one stops the compiler with the sentence that says what to write, and no other error.

set(head [[
#include "wxl/Hook.hpp"
#include "AddOns.hpp"
wxl::Hook<wxl::hooks::IsAddOnLoaded> g_hook;
int g_there = 0;
bool Named(const char* name) { return g_hook.Next(name); }
int WrongNamed(const char*) { return 0; }
bool WrongArgument(int) { return false; }
void Use(int there)
{
    (void)there;
]])
set(compile "${COMPILER}" ${TARGET_FLAG} -std=c++20 -fms-extensions -fsyntax-only "-I${INCLUDE}" "-I${EXAMPLE}")

function(check name code sentence)
    file(WRITE "${WORK}/${name}.cpp" "${head}    ${code}\n}\n")
    execute_process(COMMAND ${compile} "${WORK}/${name}.cpp"
                    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(sentence STREQUAL "")
        if(NOT status EQUAL 0)
            message(FATAL_ERROR "${name} does not compile:\n${output}")
        endif()
        return()
    endif()
    if(status EQUAL 0)
        message(FATAL_ERROR "${name} compiled")
    endif()
    string(FIND "${output}" "${sentence}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${name} did not stop on \"${sentence}\":\n${output}")
    endif()
    string(REGEX MATCHALL "error: " errors "${output}")
    list(LENGTH errors count)
    if(NOT count EQUAL 1)
        message(FATAL_ERROR "${name} has ${count} errors instead of one:\n${output}")
    endif()
endfunction()

set(types "are not those of the function of the client")
check(right "g_hook.Attach([](const char* name) -> bool { return g_hook.Next(name) || g_there; }, 3);" "")
check(right-named "g_hook.Attach<&Named>(-1);" "")
check(right-finally "g_hook.Attach([](const char* name) { return g_hook.NextFinally([] { g_there = 0; }, name); });" "")
check(result "g_hook.Attach([](const char* name) { return 1; });" "${types}")
check(argument "g_hook.Attach([](char* name) -> bool { return true; });" "${types}")
check(count "g_hook.Attach([](const char* name, int) -> bool { return true; });" "${types}")
check(named "g_hook.Attach<&WrongNamed>();" "${types}")
check(named-argument "g_hook.Attach<&WrongArgument>();" "${types}")
check(capture "g_hook.Attach([there](const char* name) -> bool { return there != 0; });" "a lambda without captures")
check(capture-argument "g_hook.Attach([there](int) -> bool { return there != 0; });" "a lambda without captures")
check(pointer "g_hook.Attach(&Named);" "or Attach<Function>() for a function")
check(pointer-argument "g_hook.Attach(&WrongArgument);" "or Attach<Function>() for a function")
check(copy "auto other = g_hook;" "deleted")
check(move "auto other = static_cast<wxl::Hook<wxl::hooks::IsAddOnLoaded>&&>(g_hook);" "deleted")
message(STATUS "a wrong hook does not compile")
