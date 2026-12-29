// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-seh-check.exe: the WXL_SEH_TRY guard through faults, filters, nesting and a last unguarded fault.

#include "wxl/Common.hpp"
#include <cstdio>
#include <cstdint>
#include <stdexcept>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

// A read and a write that may fault, each a call: the guard covers what its body calls, not the instructions of the body itself.
#define WXL_CHECK_ACCESS static __attribute__((noinline))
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

static LONG WINAPI TopLevel(EXCEPTION_POINTERS*)
{
    std::printf("unguarded fault reached the top: ok\n");
    std::fflush(stdout);
    ExitProcess(g_failures ? 1 : 0);
}

int main()
{
    DWORD code = 0;

    CHECK(ReadGuarded(nullptr, &code) == -1);
    CHECK(code == EXCEPTION_ACCESS_VIOLATION);
    int v = 42;
    CHECK(ReadGuarded(&v, &code) == 42);

    code = 0;
    CHECK(Outer(&code) == 3);
    CHECK(code == 0xE0000001);

    CHECK(Nested() == 11);

    CHECK(CppInside() == 7);

    CHECK(EarlyReturn(5) == 5);
    CHECK(EarlyReturn(0) == 0);

    for (int i = 0; i < 1000; ++i) CHECK(DeepGuarded());

    wxl::seh::Fault called;
    CHECK(CalledGuarded(&called));
    CHECK(called.code == EXCEPTION_ACCESS_VIOLATION && called.write && called.target == 0);

    wxl::seh::Fault fault;
    CHECK(WriteGuarded(&fault));
    CHECK(fault.code == EXCEPTION_ACCESS_VIOLATION && fault.write && fault.target == 0x10 && fault.address != 0);

    // A fault with no guard active must still reach the top level: run it last, through the
    // unhandled filter.
    SetUnhandledExceptionFilter(&TopLevel);
    std::printf("%d failure(s) before the final unguarded fault\n", g_failures);
    std::fflush(stdout);
    *static_cast<volatile int*>(nullptr) = 1;
    return 2;
}
