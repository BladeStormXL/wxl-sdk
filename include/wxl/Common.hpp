// SPDX-License-Identifier: GPL-3.0-or-later
// The C++ half of the toolchain layer: the structured-exception guard and small helpers.

#pragma once

#include "wxl/abi/Common.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

// WXL_SEH_TRY(wxl::seh::Catch::Any) { ... } WXL_SEH_EXCEPT { ... WXL_SEH_CODE() ... }: a fault in the body
// lands in the handler (the compiler's table-based __try; seh-check).
// No destructor may live in it. The guard covers what its body calls, not an instruction written in the
// body itself (the compiler's tables follow calls): code that may fault there goes through wxl::seh::Called.
namespace wxl::seh
{
    /// What a guard catches: every exception, or an access violation only (anything else keeps searching).
    enum class Catch : int { Any = 0, AccessViolation = 1 };

    /// The code of a C++ exception seen as a structured exception: the one Microsoft's C++ runtime raises
    /// (the client's own code does), and the one detail::Boundary raises for ours.
    constexpr DWORD kCppException = 0xE06D7363;

    inline bool Accepts(Catch what, DWORD code) noexcept
    {
        return what == Catch::Any || code == EXCEPTION_ACCESS_VIOLATION;
    }

    /// What a guard caught.
    struct Fault
    {
        DWORD     code    = 0;     ///< the exception code: 0xC0000005 an access violation
        uintptr_t address = 0;     ///< where it was raised
        uintptr_t target  = 0;     ///< for an access violation, the address read or written
        bool      write   = false; ///< for an access violation, whether it was a write
    };

    inline void Record(const EXCEPTION_RECORD* record, Fault& fault) noexcept
    {
        fault.code    = record->ExceptionCode;
        fault.address = reinterpret_cast<uintptr_t>(record->ExceptionAddress);
        if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        {
            fault.write  = record->ExceptionInformation[0] == 1;
            fault.target = static_cast<uintptr_t>(record->ExceptionInformation[1]);
        }
    }
}

namespace wxl::seh::x64
{
    /// What a guard keeps: what it catches, and what it caught. No constructor and no destructor: it lives in the
    /// function that holds the __try.
    struct Frame
    {
        Catch what;
        Fault fault;
    };

    /// The filter of a guard: accepting records the fault and has the handler run, once the frames below are unwound.
    inline int Filter(Frame& frame, EXCEPTION_POINTERS* raised) noexcept
    {
        if (!::wxl::seh::Accepts(frame.what, raised->ExceptionRecord->ExceptionCode)) return EXCEPTION_CONTINUE_SEARCH;
        ::wxl::seh::Record(raised->ExceptionRecord, frame.fault);
        return EXCEPTION_EXECUTE_HANDLER;
    }
}

// x86-64 unwinds by tables: the guard is the compiler's __try (clang, -fms-extensions), its filter above. The tables
// name the calls of the body: a fault raised in a function the body calls is caught, one raised by an instruction of
// the body itself is not. A C++ exception of this runtime that nothing in the body catches travels the same way
// and reaches a Catch::Any guard with the runtime's own code.
#define WXL_SEH_TRY(what) \
    if (::wxl::seh::x64::Frame wxl_seh_frame{ what, {} }; true) __try
#define WXL_SEH_EXCEPT __except (::wxl::seh::x64::Filter(wxl_seh_frame, GetExceptionInformation()))
#define WXL_SEH_CODE() (wxl_seh_frame.fault.code)
#define WXL_SEH_FAULT() (wxl_seh_frame.fault)

namespace wxl::seh
{
    /// Runs fn(context) from a guard's body. It is a call of its own, which the optimiser never folds
    /// into the body: what fn does is then covered by the guard.
    WXL_NOINLINE inline void Called(void (*fn)(void*), void* context) { fn(context); }
}

namespace wxl
{
    /// The length of `text` without a character that `length` cuts in its middle: for a text that was cut to that many bytes (UTF-8).
    constexpr std::size_t WholeCharacters(const char* text, std::size_t length)
    {
        std::size_t start = length;
        for (int back = 0; start > 0 && back < 4; ++back)
        {
            const auto byte = static_cast<unsigned char>(text[--start]);
            if ((byte & 0xC0) == 0x80) continue; // inside a character: its start is further back
            const std::size_t size = byte < 0xC0 ? 1 : byte < 0xE0 ? 2 : byte < 0xF0 ? 3 : 4;
            return start + size > length ? start : length;
        }
        return length; // no such text
    }

    /// The architecture of this build as wxl.json spells it in extension.arch.
    inline constexpr char kArch[] = "x64";

    /// A struct that mirrors client memory is pinned to its size at compile time.
    template <class T, std::size_t N>
    inline constexpr bool SizeIs = sizeof(T) == N;

    /// The integer behind an enum class, for flags and client fields.
    template <class E>
    constexpr std::underlying_type_t<E> ToUnderlying(E e) noexcept
    {
        return static_cast<std::underlying_type_t<E>>(e);
    }
}

#define WXL_STATIC_ASSERT_SIZE(type, size) \
    static_assert(::wxl::SizeIs<type, size>, #type " must be " #size " bytes to match the client")
