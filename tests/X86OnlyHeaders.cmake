# SPDX-License-Identifier: GPL-3.0-or-later
# cmake -DCOMPILER=<clang++> -DTARGET_FLAG=<--target=...> -DINCLUDE=<include dir> -DWORK=<dir> -P X86OnlyHeaders.cmake:
# compiles one file that includes every header of <dir>/headers.txt for a target that is not x86. Each header must
# stop the compiler with its own "<header> is x86 only: <why>" error, and the build must show no other error.

file(STRINGS "${WORK}/headers.txt" headers)
list(LENGTH headers count)
if(count EQUAL 0)
    message(FATAL_ERROR "no x86-only header listed in ${WORK}/headers.txt")
endif()

set(source "")
foreach(header IN LISTS headers)
    string(APPEND source "#include \"${header}\"\n")
endforeach()
file(WRITE "${WORK}/x86_only.cpp" "${source}")

execute_process(
    COMMAND "${COMPILER}" ${TARGET_FLAG} -std=c++20 -fms-extensions -fsyntax-only -ferror-limit=0 "-I${INCLUDE}"
            "${WORK}/x86_only.cpp"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(status EQUAL 0)
    message(FATAL_ERROR "the x86-only headers compiled for a target that is not x86")
endif()

set(missing 0)
foreach(header IN LISTS headers)
    string(FIND "${output}" "error: \"${header} is x86 only: " at)
    if(at EQUAL -1)
        message(SEND_ERROR "${header} did not stop with its x86-only #error")
        math(EXPR missing "${missing} + 1")
    endif()
endforeach()

string(REGEX MATCHALL "error: " errors "${output}")
list(LENGTH errors error_count)
if(NOT error_count EQUAL count)
    message(SEND_ERROR "${error_count} errors for ${count} x86-only headers: a header gave more than its #error\n${output}")
endif()
if(missing EQUAL 0 AND error_count EQUAL count)
    message(STATUS "${count} x86-only headers each stop with their #error")
endif()
