// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-seh-check.exe: the WXL_SEH_TRY guard through faults, filters, nesting and a last unguarded fault.

#include "wxl/Common.hpp"
#include <cstdio>
#include <cstdint>
#include <stdexcept>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

#if defined(WXL_ARCH_X86)
static DWORD Chain() { return __readfsdword(0); }
#else
// x86-64 keeps no chain of frames to leave as it was found: a guard there is a row of the image's unwind tables.
static DWORD Chain() { return 0; }
#endif

// A read and a write that may fault. In x86 they are instructions of the guard's body; in x86-64, whose guard covers
// what its body calls, they are calls.
#if defined(WXL_ARCH_X86)
#define WXL_CHECK_ACCESS static inline __attribute__((always_inline))
#else
#define WXL_CHECK_ACCESS static __attribute__((noinline))
#endif
WXL_CHECK_ACCESS int Load(volatile int* p) { return *p; }
WXL_CHECK_ACCESS void Store(volatile int* p, int value) { *p = value; }

// 1. A null read inside an Any guard lands in the handler with the AV code.
static int ReadGuarded(volatile int* p, DWORD* code)
{
    WXL_SEH_TRY(wxl::seh::Catch::Any) { return Load(p); }
    WXL_SEH_EXCEPT { *code = WXL_SEH_CODE(); return -1; }
}

// 2. An AccessViolation guard lets another code through to the outer Any guard.
static int Outer(DWORD* code)
{
    WXL_SEH_TRY(wxl::seh::Catch::Any)
    {
        WXL_SEH_TRY(wxl::seh::Catch::AccessViolation) { RaiseException(0xE0000001, 0, 0, nullptr); return 1; }
        WXL_SEH_EXCEPT { return 2; }
    }
    WXL_SEH_EXCEPT { *code = WXL_SEH_CODE(); return 3; }
}

// 3. A nested guard catches first: the inner handler runs, the outer body carries on.
static int Nested()
{
    int r = 0;
    WXL_SEH_TRY(wxl::seh::Catch::Any)
    {
        WXL_SEH_TRY(wxl::seh::Catch::AccessViolation) { r = Load(nullptr); }
        WXL_SEH_EXCEPT { r = 10; }
        r += 1;
    }
    WXL_SEH_EXCEPT { r = -100; }
    return r;
}

// 4. A C++ exception thrown and caught inside the body is the inner frame's: the guard sees nothing.
static int Thrower() { throw std::runtime_error("x"); }
static int InnerCatch()
{
    try { return Thrower(); } catch (const std::exception&) { return 7; }
}
static int CppInside()
{
    WXL_SEH_TRY(wxl::seh::Catch::AccessViolation) { return InnerCatch(); }
    WXL_SEH_EXCEPT { return -1; }
}

// 5. Early return from the body unlinks the frame.
static int EarlyReturn(int v)
{
    WXL_SEH_TRY(wxl::seh::Catch::Any) { if (v) return v; return 0; }
    WXL_SEH_EXCEPT { return -1; }
}

// 6. Fault from a deeper call, through frames with their own locals.
static void Deep(int depth, volatile int* p) { if (depth) Deep(depth - 1, p); else *p = 1; }
static bool DeepGuarded()
{
    WXL_SEH_TRY(wxl::seh::Catch::AccessViolation) { Deep(50, nullptr); return false; }
    WXL_SEH_EXCEPT { return true; }
}

// 6b. wxl::seh::Called: what the function does is covered by the guard, whatever the optimiser makes of it.
static bool CalledGuarded(wxl::seh::Fault* out)
{
    volatile int* nowhere = nullptr;
    WXL_SEH_TRY(wxl::seh::Catch::Any)
    {
        wxl::seh::Called([](void* p) { **static_cast<volatile int**>(p) = 1; }, &nowhere);
        return false;
    }
    WXL_SEH_EXCEPT { *out = WXL_SEH_FAULT(); return true; }
}

// 7. The fault says what was touched and how.
static bool WriteGuarded(wxl::seh::Fault* out)
{
    WXL_SEH_TRY(wxl::seh::Catch::Any) { Store(reinterpret_cast<volatile int*>(uintptr_t(0x10)), 1); return false; }
    WXL_SEH_EXCEPT { *out = WXL_SEH_FAULT(); return true; }
}

// 8. RtlUnwind comes back with ebx, esi and edi zeroed, and UnwindTo keeps them. The guard's own handler holds
// whatever the compiler chose in them, which changes with the optimisation level; this handler holds a known value
// in each across UnwindTo from one assembly block, so a lost register shows at every level.
#if defined(WXL_ARCH_X86)
constexpr uint32_t kHeldEbx = 0x0B0B0B0B;
constexpr uint32_t kHeldEsi = 0x51515151;
constexpr uint32_t kHeldEdi = 0xD1D1D1D1;
static volatile uint32_t g_ebxAfter = 0;
static volatile uint32_t g_esiAfter = 0;
static volatile uint32_t g_ediAfter = 0;

// Out of line and reached by name from the block below: nothing around the call saves a register for it.
extern "C" __attribute__((noinline, used)) void __cdecl wxl_seh_check_unwind(void* frame, EXCEPTION_RECORD* record)
{
    ::wxl::seh::x86::UnwindTo(frame, record);
}

extern "C" __attribute__((used)) EXCEPTION_DISPOSITION __cdecl wxl_seh_check_held(
    EXCEPTION_RECORD* record, void* establisher, CONTEXT*, void*)
{
    if (record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    auto* frame = static_cast<wxl::seh::x86::Frame*>(establisher);
    uintptr_t a = reinterpret_cast<uintptr_t>(frame);
    uintptr_t c = reinterpret_cast<uintptr_t>(record);
    uintptr_t d = 0;
    __asm__ volatile(
        "movl $0x0B0B0B0B, %%ebx\n\t"
        "movl $0x51515151, %%esi\n\t"
        "movl $0xD1D1D1D1, %%edi\n\t"
        "pushl %%ecx\n\t"
        "pushl %%eax\n\t"
        "call _wxl_seh_check_unwind\n\t"
        "addl $8, %%esp\n\t"
        "movl %%ebx, %%eax\n\t"
        "movl %%esi, %%ecx\n\t"
        "movl %%edi, %%edx"
        : "+a"(a), "+c"(c), "=d"(d)
        :
        : "ebx", "esi", "edi", WXL_ASM_CALL_LOSES);
    g_ebxAfter = a;
    g_esiAfter = c;
    g_ediAfter = d;
    frame->Unlink();
    __builtin_longjmp(frame->jump, 1);
}
__asm__(".safeseh _wxl_seh_check_held");

static bool HeldAcrossUnwind()
{
    WXL_SEH_TRY(wxl::seh::Catch::Any)
    {
        // The guard's frame, with this check's handler in place of the guard's.
        *const_cast<void* volatile*>(&wxl_seh_frame.handler) = reinterpret_cast<void*>(&wxl_seh_check_held);
        *static_cast<volatile int*>(nullptr) = 1;
        return false;
    }
    WXL_SEH_EXCEPT { return true; }
}
#endif

static LONG WINAPI TopLevel(EXCEPTION_POINTERS*)
{
    std::printf("unguarded fault reached the top: ok\n");
    std::fflush(stdout);
    ExitProcess(g_failures ? 1 : 0);
}

int main()
{
    const DWORD chain = Chain();
    DWORD code = 0;

    CHECK(ReadGuarded(nullptr, &code) == -1);
    CHECK(code == EXCEPTION_ACCESS_VIOLATION);
    CHECK(Chain() == chain);
    int v = 42;
    CHECK(ReadGuarded(&v, &code) == 42);
    CHECK(Chain() == chain);

    code = 0;
    CHECK(Outer(&code) == 3);
    CHECK(code == 0xE0000001);
    CHECK(Chain() == chain);

    CHECK(Nested() == 11);
    CHECK(Chain() == chain);

    CHECK(CppInside() == 7);
    CHECK(Chain() == chain);

    CHECK(EarlyReturn(5) == 5);
    CHECK(EarlyReturn(0) == 0);
    CHECK(Chain() == chain);

    for (int i = 0; i < 1000; ++i) CHECK(DeepGuarded());
    CHECK(Chain() == chain);

    wxl::seh::Fault called;
    CHECK(CalledGuarded(&called));
    CHECK(called.code == EXCEPTION_ACCESS_VIOLATION && called.write && called.target == 0);
    CHECK(Chain() == chain);

    wxl::seh::Fault fault;
    CHECK(WriteGuarded(&fault));
    CHECK(fault.code == EXCEPTION_ACCESS_VIOLATION && fault.write && fault.target == 0x10 && fault.address != 0);
    CHECK(Chain() == chain);

#if defined(WXL_ARCH_X86)
    CHECK(HeldAcrossUnwind());
    CHECK(g_ebxAfter == kHeldEbx);
    CHECK(g_esiAfter == kHeldEsi);
    CHECK(g_ediAfter == kHeldEdi);
    CHECK(Chain() == chain);
#endif

    // A fault with no guard active must still reach the top level: run it last, through the
    // unhandled filter, so a stale frame would show up as a crash or a wrong exit code.
    SetUnhandledExceptionFilter(&TopLevel);
    std::printf("%d failure(s) before the final unguarded fault\n", g_failures);
    std::fflush(stdout);
    *static_cast<volatile int*>(nullptr) = 1;
    return 2;
}
