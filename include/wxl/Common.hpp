// SPDX-License-Identifier: GPL-3.0-or-later
// The C++ half of the toolchain layer: the structured-exception guard and small helpers.

#pragma once

#include "wxl/abi/Common.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

// WXL_SEH_TRY(wxl::seh::Catch::Any) { ... } WXL_SEH_EXCEPT { ... WXL_SEH_CODE() ... }: a fault in the body
// lands in the handler (x86: a hand-made fs:[0] frame; x86-64: the compiler's table-based __try; seh-check).
// No destructor may live in it. In x86-64 the guard covers what its body calls, not an instruction written in the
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

#if defined(WXL_ARCH_X86)

/// The dispatcher's entry for a guard frame, a C function so the image's SafeSEH table can name it.
extern "C" inline EXCEPTION_DISPOSITION __cdecl wxl_seh_x86_handle(EXCEPTION_RECORD* record, void* establisher,
                                                                    CONTEXT*, void*);

/// What a call made from an assembly block loses besides eax, ecx and edx: memory, the flags, the vector registers
/// (xmm, and mm, which share their storage with the x87 stack) and the x87 stack. clang knows a call's losses from
/// the block's operands and this list alone: a value the compiler holds in one of them over the call is otherwise
/// read back wrong. Every block that calls ends its list with this; eax, ecx and edx are each an operand of the
/// block or named before it.
#define WXL_ASM_CALL_LOSES \
    "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", \
    "mm0", "mm1", "mm2", "mm3", "mm4", "mm5", "mm6", "mm7", \
    "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)"

namespace wxl::seh::x86
{
    /// The head of the thread's handler chain, fs:[0].
    inline void* ChainHead() noexcept
    {
        void* head;
        __asm__ volatile("movl %%fs:0, %0" : "=r"(head));
        return head;
    }

    inline void SetChainHead(void* head) noexcept
    {
        __asm__ volatile("movl %0, %%fs:0" : : "r"(head) : "memory");
    }

    /// Unwinds the frames above `frame`. RtlUnwind on x86 comes back through NtContinue with the
    /// context it captured on entry, where ebx, esi and edi are zero: they are kept around the call,
    /// as __global_unwind2 of Microsoft's C runtime does.
    inline void UnwindTo(void* frame, EXCEPTION_RECORD* record) noexcept
    {
        auto* unwind = &RtlUnwind;
        __asm__ volatile(
            "pushl %%ebx\n\t"
            "pushl %%esi\n\t"
            "pushl %%edi\n\t"
            "pushl %%ebp\n\t"
            "pushl $0\n\t"
            "pushl %1\n\t"
            "pushl $0\n\t"
            "pushl %0\n\t"
            "call *%2\n\t"
            "popl %%ebp\n\t"
            "popl %%edi\n\t"
            "popl %%esi\n\t"
            "popl %%ebx"
            : "+a"(frame), "+c"(record), "+d"(unwind)
            :
            : WXL_ASM_CALL_LOSES);
    }

    /// The words __builtin_setjmp keeps.
    constexpr int kJumpBufferWords = 5;

    /// One registration on the thread's handler chain: the EXCEPTION_REGISTRATION_RECORD the
    /// dispatcher walks, then ours.
    struct Frame
    {
        Frame*         prev;
        void*          handler;
        Catch          what;
        Fault          fault;
        volatile bool  linked;
        void*          jump[kJumpBufferWords];

        /// Links the frame; the guard's __builtin_setjmp follows at once.
        explicit Frame(Catch c) noexcept
            : prev(static_cast<Frame*>(ChainHead())), handler(reinterpret_cast<void*>(&wxl_seh_x86_handle)),
              what(c), fault(), linked(true)
        {
            SetChainHead(this);
        }
        ~Frame() { Unlink(); }
        Frame(const Frame&)            = delete;
        Frame& operator=(const Frame&) = delete;

        void Unlink() noexcept
        {
            if (!linked) return;
            linked = false;
            SetChainHead(prev);
        }
    };
}

/// The first-pass filter of a guard frame: accepting unwinds the frames below, unlinks ours and jumps
/// to the guard's handler. `used`, so the SafeSEH entry below always has its symbol.
extern "C" inline __attribute__((used)) EXCEPTION_DISPOSITION __cdecl wxl_seh_x86_handle(
    EXCEPTION_RECORD* record, void* establisher, CONTEXT*, void*)
{
    using ::wxl::seh::x86::Frame;
    if (record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    Frame* frame = static_cast<Frame*>(establisher);
    if (!::wxl::seh::Accepts(frame->what, record->ExceptionCode)) return ExceptionContinueSearch;
    ::wxl::seh::Record(record, frame->fault);
    ::wxl::seh::x86::UnwindTo(frame, record);
    frame->Unlink();
    __builtin_longjmp(frame->jump, 1);
}
__asm__(".safeseh _wxl_seh_x86_handle");

#define WXL_SEH_TRY(what) \
    if (::wxl::seh::x86::Frame wxl_seh_frame(what); __builtin_setjmp(wxl_seh_frame.jump) == 0)
#define WXL_SEH_EXCEPT else
#define WXL_SEH_CODE() (wxl_seh_frame.fault.code)
#define WXL_SEH_FAULT() (wxl_seh_frame.fault)

#else // x86-64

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

#endif // WXL_ARCH_X86

namespace wxl::seh
{
    /// Runs fn(context) from a guard's body. In x86-64 it is a call of its own, which the optimiser never folds
    /// into the body: what fn does is then covered by the guard. In x86 it is fn(context) written in place.
#if defined(WXL_ARCH_X86)
    WXL_FORCEINLINE void Called(void (*fn)(void*), void* context) { fn(context); }
#else
    WXL_NOINLINE inline void Called(void (*fn)(void*), void* context) { fn(context); }
#endif
}

namespace wxl
{
    /// The architecture of this build as wxl.json spells it in extension.arch: "x86" or "x64".
#if defined(WXL_ARCH_X86)
    inline constexpr char kArch[] = "x86";
#else
    inline constexpr char kArch[] = "x64";
#endif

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
