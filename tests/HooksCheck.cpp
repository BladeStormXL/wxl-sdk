// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-hooks-check.exe: wxl::Hook over the made-up client of FakeHooks.hpp: the order, the way on, the refusals, what leaves a hook.

#include "FakeCore.hpp"
#include "FakeHooks.hpp"

#include "AddOns.hpp"
#include "wxl/Hook.hpp"

#include <csetjmp>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>

using namespace wxl;

// Written by hand, as AddOns.hpp: functions of no client.
namespace wxl::hooks
{
    struct Point
    {
        float x, y, z;
    };
    struct Unit;

    struct Sum
    {
        using Function = int(int, int);
        static constexpr const char* Name      = "Sum";
        static constexpr uint64_t    Signature = 1, Layout = 2;
    };
    struct Nothing
    {
        using Function = void(Unit* self);
        static constexpr char     Name[]    = "Unit::Nothing";
        static constexpr uint64_t Signature = 3, Layout = 4;
    };
    struct Position
    {
        using Function = Point(const Unit* self);
        static constexpr const char* Name      = "Unit::Position";
        static constexpr uint64_t    Signature = 5, Layout = 6;
    };
    struct Move
    {
        using Function = void(Unit* self, Point to);
        static constexpr const char* Name      = "Unit::Move";
        static constexpr uint64_t    Signature = 7, Layout = 8;
    };
}

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    std::string       g_order;
    Hook<hooks::Sum>  g_a, g_b;
    constinit Hook<hooks::Sum>                  g_c; // nothing of it runs before the extension
    Hook<hooks::Nothing>                        g_nothing;
    Hook<hooks::Nothing, ReadsFields>           g_reads;
    Hook<hooks::IsAddOnLoaded>                  g_loaded;
    Hook<hooks::Position>                       g_position;
    Hook<hooks::Position, ReadsFields>          g_positionRead;

    static_assert(!std::is_copy_constructible_v<Hook<hooks::Sum>> && !std::is_move_constructible_v<Hook<hooks::Sum>> &&
                  !std::is_move_assignable_v<Hook<hooks::Sum>>);
    // The layout: only when the author says so. A structure in the call itself does not ask for it.
    static_assert(!Hook<hooks::Nothing>::kReadsFields && Hook<hooks::Nothing, ReadsFields>::kReadsFields &&
                  !Hook<hooks::Position>::kReadsFields && !Hook<hooks::Move>::kReadsFields && Hook<hooks::Move, ReadsFields>::kReadsFields);
    static_assert(!HookedFunction<int> && HookedFunction<hooks::Sum>);

    int Named(int a, int b)
    {
        g_order += "n";
        return g_b.Next(a, b) * 2;
    }

    int CallSum(int a, int b) { return static_cast<int>(fake::hooks::First(*fake::hooks::FunctionOf("Sum"))(uint64_t(a), uint64_t(b), 0, 0)); }

    jmp_buf g_jump;
    int     g_ended = 0, g_released = 0;
    struct Counted
    {
        ~Counted() { ++g_ended; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CHECK(g_a.Attach([](int, int) { return 0; }).Code() == WXL_HOOK_NOT_NOW); // before the extension has started

    WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "hooks-check", "1.0.0"));

    // A client without hooks: said once for each, and nothing else.
    {
        const HookAnswer none = g_a.Attach([](int, int) { return 0; });
        CHECK(!none && none.Code() == WXL_HOOK_ABSENT && !g_a && Hook<hooks::Sum>::Can().Code() == WXL_HOOK_ABSENT);
        CHECK(fake::g_log.size() == 1 && fake::Logged("hooks-check: no hook on Sum: this client, or this core, has no hooks by name"));
    }

    fake::hooks::Publish();
    for (const char* f : { "Sum=7", "Unit::Nothing", "Unit::Position", "IsAddOnLoaded=false" }) CHECK(fake::hooks::Add(f));
    fake::hooks::Function& sum = *fake::hooks::FunctionOf("Sum");
    CHECK(Hook<hooks::Sum>::Can() && CallSum(1, 2) == 7);

    // Before, after and instead; the order; the way on read again as the others come and go.
    CHECK(g_a.Attach([](int a, int b) {
        g_order += "a";
        return a == 100 ? -1 : g_a.Next(a, b) + 1;
    }));
    CHECK(g_a && CallSum(1, 2) == 8 && CallSum(100, 0) == -1 && sum.calls == 2);
    CHECK(g_a.Attach([](int, int) { return 0; }).Code() == WXL_HOOK_ALREADY && CallSum(1, 2) == 8);
    CHECK(g_b.Attach<&Named>(-5));
    CHECK(g_c.Attach([](int a, int b) { return g_order += "c", g_c.Next(a, b); }));
    g_order.clear();
    CHECK(CallSum(1, 2) == 16 && g_order == "nca");
    g_c.Detach();
    g_order.clear();
    CHECK(!g_c && CallSum(1, 2) == 16 && g_order == "na" && fake::hooks::g_detached == 1);
    CHECK(g_c.Attach([](int a, int b) { return g_c.Next(a, b); }, 9) && CallSum(1, 2) == 16);
    std::thread([] { CHECK(CallSum(1, 2) == 16); }).join();
    g_a.Detach(), g_b.Detach(), g_c.Detach(), g_c.Detach();
    CHECK(CallSum(1, 2) == 7 && fake::hooks::g_detached == 4);
    {
        Hook<hooks::Sum> shorter;
        CHECK(shorter.Attach([](int, int) { return 5; }) && CallSum(1, 2) == 5);
    }
    CHECK(CallSum(1, 2) == 7 && fake::hooks::g_detached == 5);
    // On another thread it is off all the same, and the object can be put on again: once.
    CHECK(g_a.Attach([](int a, int b) { return g_a.Next(a, b) + 1; }) && CallSum(1, 2) == 8);
    std::thread([] { g_a.Detach(); }).join();
    CHECK(!g_a && CallSum(1, 2) == 7 && g_a.Attach([](int a, int b) { return g_a.Next(a, b) + 1; }) && CallSum(1, 2) == 8);
    // From inside the hook, whose call goes on.
    g_a.Detach();
    CHECK(g_a.Attach([](int a, int b) { return g_a.Detach(), g_a.Next(a, b) + 1; }) && CallSum(1, 2) == 8 && !g_a && CallSum(1, 2) == 7);

    // The refusals, in the words of the answer.
    const auto refusal = [&](uint32_t state) {
        fake::hooks::FunctionOf("Unit::Nothing")->state = state;
        const HookAnswer said = g_nothing.Attach([](hooks::Unit* self) { g_nothing.Next(self); });
        CHECK(said.Code() == state && !g_nothing && said.Message() == std::string(HookReason(state)));
        return std::string(said.Message());
    };
    std::string before;
    for (const uint32_t why : { WXL_HOOK_NO_NAME, WXL_HOOK_CHANGED, WXL_HOOK_NO_PLACE, WXL_HOOK_KEPT, WXL_HOOK_COPIED, WXL_HOOK_SEVERAL,
                                WXL_HOOK_VARIADIC, WXL_HOOK_NO_LIST, WXL_HOOK_NOT_NOW, WXL_HOOK_ARGUMENT, WXL_HOOK_ALTERED, WXL_HOOK_LAYOUT,
                                WXL_HOOK_DENIED, WXL_HOOK_ABSENT, WXL_HOOK_ALREADY })
    {
        const std::string said = refusal(why);
        CHECK(!said.empty() && said != before && said != HookReason(9999));
        before = said;
    }
    fake::hooks::FunctionOf("Unit::Nothing")->state = WXL_HOOK_CAN;
    fake::hooks::FunctionOf("Unit::Nothing")->layout = 40; // the hook that reads says 4
    CHECK(g_reads.Attach([](hooks::Unit* self) { g_reads.Next(self); }).Code() == WXL_HOOK_LAYOUT && !g_reads);
    CHECK(g_nothing.Attach([](hooks::Unit* self) { g_nothing.Next(self); }) && g_nothing);
    // A result by value: its fields are in the signature, so the layout is that of what is behind the pointers, and only for who reads there.
    fake::hooks::FunctionOf("Unit::Position")->layout = 60; // the header says 6
    CHECK(g_position.Attach([](const hooks::Unit* self) { return g_position.Next(self); }) && g_position);
    CHECK(g_positionRead.Attach([](const hooks::Unit* self) { return g_positionRead.Next(self); }).Code() == WXL_HOOK_LAYOUT && !g_positionRead);
    sum.signature = 11;
    CHECK(g_a.Attach([](int, int) { return 0; }).Code() == WXL_HOOK_CHANGED);
    sum.signature = 0;
    fake::g_lowLevel = false;
    CHECK(g_a.Attach([](int, int) { return 0; }).Code() == WXL_HOOK_DENIED);
    fake::g_lowLevel = true;

    // A result that is no whole register.
    CHECK(g_loaded.Attach([](const char* name) -> bool { return *name == 'x' || g_loaded.Next(name); }));
    CHECK(fake::hooks::Call("IsAddOnLoaded xyz") && fake::hooks::Call("IsAddOnLoaded abc") &&
          fake::Logged("hooks: IsAddOnLoaded(xyz) = true") && fake::Logged("hooks: IsAddOnLoaded(abc) = false"));

    // No C++ exception leaves a hook: the log names the function, and what goes on is no exception that a frame of the client could meet.
    CHECK(g_a.Attach([](int, int) -> int { throw std::runtime_error("mine"); }));
    CHECK(fake::FaultOf([] { CallSum(1, 2); }) == seh::kCppException);
    CHECK(fake::Logged("hooks-check: a C++ exception left the hook of Sum: the client cannot go on"));
    g_a.Detach();
    // One that stays inside is the author's.
    CHECK(g_a.Attach([](int a, int b) {
        try
        {
            throw std::runtime_error("mine");
        }
        catch (const std::exception&)
        {
            return g_a.Next(a, b) + 3;
        }
    }));
    CHECK(CallSum(1, 2) == 10);
    g_a.Detach();
    // A fault is not taken for an exception: whoever guards the call gets it as it is.
    static volatile int* const absent = nullptr;
    CHECK(g_a.Attach([](int, int) -> int { return *absent; }));
    CHECK(fake::FaultOf([] { CallSum(1, 2); }) == static_cast<DWORD>(EXCEPTION_ACCESS_VIOLATION));
    g_a.Detach();

    // Next that does not come back, for a script error jumps over the hook: past it unharmed, and NextFinally has what must be released.
    CHECK(g_a.Attach([](int a, int b) {
        const int said = g_a.NextFinally([] { ++g_released; }, a, b);
        ++g_ended;
        return said;
    }));
    CHECK(CallSum(1, 2) == 7 && g_released == 1 && g_ended == 1);
    CHECK(g_b.Attach([](int, int) -> int { longjmp(g_jump, 1); }, 1)); // behind it, as the client's function would
    volatile int jumped = 0;
    if (!setjmp(g_jump)) CallSum(1, 2);
    else jumped = 1;
    CHECK(jumped == 1 && g_released == 2 && g_ended == 1);
    g_a.Detach();
    CHECK(g_a.Attach([](int a, int b) {
        const Counted counted;
        return g_a.Next(a, b);
    }));
    if (!setjmp(g_jump)) CallSum(1, 2);
    else jumped = 2;
    CHECK(jumped == 2);
    std::printf("a destructor under a jump %s\n", g_ended == 1 ? "is not run" : "is run");
    {
        int              calls = 0;
        static int*      seen;
        seen = &calls;
        g_nothing.Detach();
        CHECK(g_nothing.Attach([](hooks::Unit* self) { g_nothing.NextFinally([] { ++*seen; }, self); }));
        fake::hooks::First(*fake::hooks::FunctionOf("Unit::Nothing"))(0, 0, 0, 0);
        CHECK(calls == 1);
    }

    // The core took a hook away by itself: the end of the object is quiet.
    CHECK(g_loaded);
    fake::hooks::FunctionOf("IsAddOnLoaded")->on.clear();
    const size_t lines = fake::g_log.size();
    g_loaded.Detach();
    CHECK(!g_loaded && fake::g_log.size() == lines);

    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
