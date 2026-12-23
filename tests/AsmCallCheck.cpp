// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-asm-call-check.exe: a block that calls the client declares what the call loses. ObjectThis's block is inlined
// into functions shaped like script functions, with a stand-in for the client's function that overwrites every
// register a call may: the state, an integer and two floats held over the call come back as they went in. Built at
// -O2 whatever the build type: without the declared losses the compiler keeps the state in ECX over the call.

#include "wxl/game/Script.hpp"

#include <cstdint>
#include <cstdio>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    uint32_t g_seenState = 0, g_seenType = 0;

    /// Called as FrameScript_GetObjectThis: the state in ESI, the type id at [esp + 4]. It answers the state plus
    /// the type id and leaves nothing a call may lose as it was: EAX, ECX, EDX, the flags and xmm0 to xmm7.
    __declspec(naked) void StandIn()
    {
        __asm {
            mov  g_seenState, esi
            mov  eax, [esp + 4]
            mov  g_seenType, eax
            add  eax, esi
            mov  ecx, 0xC0C0C0C0
            mov  edx, 0xD0D0D0D0
            movd xmm0, ecx
            pshufd xmm0, xmm0, 0
            movaps xmm1, xmm0
            movaps xmm2, xmm0
            movaps xmm3, xmm0
            movaps xmm4, xmm0
            movaps xmm5, xmm0
            movaps xmm6, xmm0
            movaps xmm7, xmm0
            cmp  ecx, edx
            ret
        }
    }

    // What a script function calls next with the state, as the client's lua_toboolean: never inlined, so the state
    // is still wanted in a register after the block.
    volatile uint32_t g_tookState = 0, g_tookIndex = 0;
    __declspec(noinline) int __cdecl TakeState(void* state, int index)
    {
        g_tookState = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(state));
        g_tookIndex = static_cast<uint32_t>(index);
        return index + 1;
    }

    volatile int   g_typeId = 7;
    volatile float g_scale = 1.5f;
    volatile int   g_count = 3;

    /// Shaped like a script method: the object, then the state again. The state is the only argument, as in the
    /// client's int(__cdecl*)(lua_State*).
    __declspec(noinline) int __cdecl LikeSetter(void* state)
    {
        const uintptr_t fn = reinterpret_cast<uintptr_t>(&StandIn);
        void* self = wxl::game::script::detail::CallObjectThis(fn, state, g_typeId);
        const int next = TakeState(state, 2);
        return static_cast<int>(reinterpret_cast<uintptr_t>(self)) + next;
    }

    /// Floats and an integer computed before the call and used after it.
    __declspec(noinline) float __cdecl LikeGetter(void* state, float a, float b)
    {
        const uintptr_t fn = reinterpret_cast<uintptr_t>(&StandIn);
        const float x = a * g_scale;
        const float y = b + g_scale;
        const int   n = g_count * 5;
        void* self = wxl::game::script::detail::CallObjectThis(fn, state, g_typeId);
        TakeState(state, n);
        return x + y + static_cast<float>(n) + (self ? 0.0f : 1000.0f);
    }

    /// Two calls in a row with different states: the second state is not what the first call left.
    __declspec(noinline) int __cdecl LikeTwo(void* first, void* second)
    {
        const uintptr_t fn = reinterpret_cast<uintptr_t>(&StandIn);
        void* a = wxl::game::script::detail::CallObjectThis(fn, first, 1);
        void* b = wxl::game::script::detail::CallObjectThis(fn, second, 2);
        TakeState(second, 9);
        TakeState(first, 8);
        return static_cast<int>(reinterpret_cast<uintptr_t>(a) + reinterpret_cast<uintptr_t>(b));
    }
}

int main()
{
    void* const state = reinterpret_cast<void*>(uintptr_t{0x00123400});

    const int setter = LikeSetter(state);
    CHECK(g_seenState == 0x00123400 && g_seenType == 7);
    CHECK(g_tookState == 0x00123400); // the state after the call, not what the callee left in ECX
    CHECK(g_tookIndex == 2);
    CHECK(setter == 0x00123400 + 7 + 3);

    const float getter = LikeGetter(state, 2.0f, 4.0f);
    CHECK(g_tookState == 0x00123400 && g_tookIndex == 15);
    CHECK(getter == 3.0f + 5.5f + 15.0f); // the floats held over the call, not what the callee left in xmm

    void* const other = reinterpret_cast<void*>(uintptr_t{0x00567800});
    const int two = LikeTwo(state, other);
    CHECK(g_tookState == 0x00123400 && g_tookIndex == 8);
    CHECK(two == 0x00123400 + 1 + 0x00567800 + 2);

    if (g_failures) std::printf("%d check(s) failed\n", g_failures);
    else std::printf("asm-call-check: ok\n");
    return g_failures ? 1 : 0;
}
