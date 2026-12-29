// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-interface-check.exe: wxl::Interface and wxl::InterfaceEvent over the fake interface and script services.

#include "FakeCore.hpp"
#include "FakeInterface.hpp"

#include "wxl/Interface.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    constexpr size_t kNone = size_t(-1);

    bool g_throwAtLoad = false; ///< whether the load handler that throws does

    /// Where a line is in the fake core's log, the last one when it is there several times.
    size_t Line(const std::string& line)
    {
        for (size_t i = fake::g_log.size(); i-- > 0;)
            if (fake::g_log[i] == line) return i;
        return kNone;
    }

    bool Logged(const std::string& line) { return Line(line) != kNone; }

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }

    std::string g_files;         ///< what a load of files was asked for
    bool        g_loads  = true; ///< whether it is done
    int         g_closed = 0;

    // WXL_Check_Double(n): twice n; an error for anything but a number.
    int __cdecl Double(void* state)
    {
        const WXL_LuaApi& lua = fake::ui::g_luaApi;
        if (lua.ArgCount(state) != 1 || lua.Type(state, 1) != 3) lua.Error(state, "a number is expected");
        lua.PushNumber(state, 2 * lua.ToNumber(state, 1));
        return 1;
    }

    // WXL_Check_Stack(a, b): what the stack holds after one push, and what a negative index reads.
    int g_countAfterPush = 0, g_typeOfTop = 0, g_typeUnder = 0, g_typeBelowAll = 0;
    int __cdecl Stack(void* state)
    {
        const WXL_LuaApi& lua = fake::ui::g_luaApi;
        lua.PushString(state, "pushed");
        g_countAfterPush = lua.ArgCount(state);
        g_typeOfTop      = lua.Type(state, -1);
        g_typeUnder      = lua.Type(state, -2);
        g_typeBelowAll   = lua.Type(state, -4);
        return 0;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // The service is absent until the core publishes it.
    Service<Interface> ui;
    CHECK(!ui);
    fake::Publish(WXL_INTERFACE_API_NAME, WXL_INTERFACE_API_VERSION, const_cast<WXL_InterfaceApi*>(&fake::ui::g_interfaceApi));
    CHECK(ui);
    if (!ui) return 1;

    // A name the core refuses gives an empty event, which is never ready and never raised.
    {
        const std::string longest(WXL_INTERFACE_MAX_EVENT_NAME, 'A'), tooLong(WXL_INTERFACE_MAX_EVENT_NAME + 1, 'A');
        CHECK(!ui->AddEvent(nullptr));
        CHECK(!ui->AddEvent(""));
        CHECK(!ui->AddEvent(tooLong.c_str()));
        CHECK(!ui->AddEvent("CHECK_NOWHERE", 0));
        CHECK(!ui->AddEvent("CHECK_ADDON", Interface::Addon));
        CHECK(!ui->AddEvent("CHECK_ADDON", Interface::Game | Interface::Addon));
        CHECK(ui->AddEvent(longest.c_str()));
        const InterfaceEvent none;
        CHECK(!none && none.Id() == 0 && !none.Ready());
        CHECK(Code(none.Raise()) == Error::InvalidArgument && Code(none.Raise(1)) == Error::InvalidArgument);
        CHECK(Code(none.Raise([](void*) { return 0; })) == Error::InvalidArgument);
    }

    // An event exists in the interfaces it was declared for, from their next load on.
    const InterfaceEvent both = ui->AddEvent("CHECK_BOTH");
    const InterfaceEvent game = ui->AddEvent("CHECK_GAME", Interface::Game);
    CHECK(both && game && both.Id() != game.Id());
    CHECK(Logged("interface: event CHECK_BOTH declared for glue+game") && Logged("interface: event CHECK_GAME declared for game"));
    CHECK(ui->AddEvent("CHECK_BOTH", Interface::Glue).Id() == both.Id());
    CHECK(ui->AddEvent("check_Both").Id() == both.Id()); // event names are compared without case
    CHECK(!both.Ready() && Code(both.Raise()) == Error::NotFound);

    fake::ui::Load(WXL_INTERFACE_GLUE);
    CHECK(both.Ready() && !game.Ready());
    {
        int pushes = 0;
        CHECK(Code(game.Raise([&](void*) { return ++pushes; })) == Error::NotFound && pushes == 0);
    }
    const InterfaceEvent late = ui->AddEvent("CHECK_LATE", Interface::Glue);
    CHECK(late && !late.Ready());

    // Without values the event needs no wxl.lua; with values and no wxl.lua it is not raised.
    CHECK(both.Raise());
    CHECK(Logged("interface: CHECK_BOTH raised in glue"));
    CHECK(Code(both.Raise(1)) == Error::Unsupported);
    CHECK(!Logged("interface: CHECK_BOTH raised in glue: 1"));

    // Plain values are pushed in order: numbers, C strings, booleans, nullptr for nil.
    fake::Publish(WXL_LUA_API_NAME, WXL_LUA_API_VERSION, const_cast<WXL_LuaApi*>(&fake::ui::g_luaApi));
    {
        const char* text  = "three";
        const char* empty = nullptr;
        char        own[] = "mine";
        CHECK(both.Raise(3, text, true, nullptr, 2.5f, false, uint8_t(7), "literal", own, empty, -1.25));
        CHECK(Logged("interface: CHECK_BOTH raised in glue: 3, \"three\", true, nil, 2.5, false, 7, \"literal\", \"mine\", nil, -1.25"));
    }

    // A lambda pushes what it wants, captures included, and answers how many values.
    {
        const WXL_LuaApi& lua   = fake::ui::g_luaApi;
        const double      value = 42;
        CHECK(both.Raise([&](void* state) {
            lua.PushNumber(state, value);
            lua.NewTable(state);
            lua.SetFieldNumber(state, "n", 1);
            lua.SetFieldString(state, "s", "x");
            lua.SetFieldBoolean(state, "b", 1);
            return 2;
        }));
        CHECK(Logged("interface: CHECK_BOTH raised in glue: 42, {n=1, s=\"x\", b=true}"));

        // A push that raises a script error: the event is not raised, and the caller goes on.
        static int after;
        after = 0;
        CHECK(Code(both.Raise([](void* state) {
            fake::ui::g_luaApi.PushNumber(state, 1);
            fake::ui::g_luaApi.Error(state, "no");
            ++after;
            return 1;
        })) == Error::InvalidArgument);
        CHECK(after == 0 && Logged("interface: CHECK_BOTH not raised, its arguments raised: no"));
        CHECK(fake::g_refused.empty());
    }

    // A C++ exception out of a push, of a value that converts, of the load handler: a fault for the core's guard.
    {
        struct Bad
        {
            operator const char*() const { throw 7; }
        };
        const DWORD thrown = wxl::seh::kCppException;
        CHECK(fake::FaultOf([&] { (void)both.Raise([](void*) -> int { throw 7; }); }) == thrown);
        CHECK(fake::FaultOf([&] { (void)both.Raise(1, Bad{}); }) == thrown);
        CHECK(ui->OnLoad(Interface::Glue, [](const WXL_InterfaceLoad&) { if (g_throwAtLoad) throw 7; }));
        g_throwAtLoad = true;
        CHECK(fake::FaultOf([] { fake::ui::Load(WXL_INTERFACE_GLUE); }) == thrown);
        g_throwAtLoad       = false;
        fake::ui::g_running = nullptr;
        CHECK(both.Raise(1)); // and the process goes on
    }

    // The next load gives the late event to its interface, and takes the glue-only one away in game.
    fake::ui::Load(WXL_INTERFACE_GLUE);
    CHECK(late.Ready() && late.Raise("now"));
    CHECK(Logged("interface: CHECK_LATE raised in glue: \"now\""));
    // A name declared again for one more interface: the same event, with both.
    CHECK(ui->AddEvent("CHECK_GAME", Interface::Glue).Id() == game.Id() && !game.Ready());
    fake::ui::Load(WXL_INTERFACE_GAME);
    CHECK(both.Ready() && game.Ready() && !late.Ready());
    CHECK(game.Raise(1) && Code(late.Raise(1)) == Error::NotFound);
    fake::ui::Load(WXL_INTERFACE_GLUE);
    CHECK(game.Ready());

    // Scripts: at each load of their interfaces, at their moment, and not on what is loaded already.
    fake::ui::Reset();
    fake::g_log.clear();
    fake::ui::Load(WXL_INTERFACE_GLUE); // load 1
    CHECK(ui->AddScript("after-both", "", Interface::Glue | Interface::Game));
    CHECK(ui->AddScript("before-game", "", Interface::Game, Interface::BeforeLoad));
    CHECK(ui->AddScript("after-addon", "", Interface::Addon, Interface::AfterLoad));
    CHECK(ui->AddScript("around-addon", "", Interface::Addon, Interface::BeforeLoad | Interface::AfterLoad));
    CHECK(Code(ui->AddScript(nullptr, "", Interface::Game)) == Error::InvalidArgument);
    CHECK(ui->AddScript("", "", Interface::Game)); // an empty chunk name is taken
    CHECK(Code(ui->AddScript("x", nullptr, Interface::Game)) == Error::InvalidArgument);
    CHECK(Code(ui->AddScript("x", "", 0)) == Error::InvalidArgument);
    CHECK(Code(ui->AddScript("x", "", Interface::Game, 0)) == Error::InvalidArgument);
    CHECK(!Logged("interface: script after-both run after load 1 (glue)"));

    // The load handler: before and after, with the load, and before the scripts of that moment.
    CHECK(ui->OnLoad(Interface::Game | Interface::Addon, [](const WXL_InterfaceLoad& load) {
        CHECK(load.structSize == sizeof(WXL_InterfaceLoad));
        CHECK((load.where == WXL_INTERFACE_ADDON) == (load.addon != nullptr));
        fake::Log(WXL_LOG_INFO, "check", "%s %s %s %s", load.when == WXL_INTERFACE_BEFORE_LOAD ? "before" : "after",
                  fake::ui::Screen(load.where), load.toc, load.addon ? load.addon : "-");
    }));
    CHECK(Code(ui->OnLoad(0, [](const WXL_InterfaceLoad&) {})) == Error::InvalidArgument);

    fake::ui::Load(WXL_INTERFACE_GLUE);           // load 2
    fake::ui::Load(WXL_INTERFACE_GAME);           // load 3
    fake::ui::Load(WXL_INTERFACE_ADDON, "Extra"); // load 4
    fake::ui::Load(WXL_INTERFACE_GAME);           // load 5, a reload
    CHECK(Logged("interface: script after-both run after load 2 (glue)"));
    CHECK(!Logged("interface: script before-game run before load 2 (glue)") && !Logged("check: before glue Interface\\GlueXML\\GlueXML.toc -"));
    {
        const size_t starts     = Line("interface: load 3 starts: game");
        const size_t beforeGame = Line("interface: script before-game run before load 3 (game)");
        const size_t over       = Line("interface: load 3 is over: game");
        const size_t afterBoth  = Line("interface: script after-both run after load 3 (game)");
        CHECK(beforeGame != kNone && over != kNone && afterBoth != kNone);
        CHECK(starts < beforeGame && beforeGame < over && over < afterBoth);
        // Two game loads so far: the first "before" line is load 3's.
        size_t firstBefore = kNone, firstAfter = kNone;
        for (size_t i = 0; i < fake::g_log.size(); ++i)
        {
            if (firstBefore == kNone && fake::g_log[i] == "check: before game Interface\\FrameXML\\FrameXML.toc -") firstBefore = i;
            if (firstAfter == kNone && fake::g_log[i] == "check: after game Interface\\FrameXML\\FrameXML.toc -") firstAfter = i;
        }
        CHECK(firstBefore != kNone && firstAfter != kNone);
        CHECK(starts < firstBefore && firstBefore < beforeGame && over < firstAfter && firstAfter < afterBoth);
    }
    CHECK(Logged("check: before addon Interface\\AddOns\\Extra\\Extra.toc Extra") && Logged("check: after addon Interface\\AddOns\\Extra\\Extra.toc Extra"));
    CHECK(Logged("interface: script after-addon run after load 4 (addon Extra)"));
    CHECK(Logged("interface: script around-addon run before load 4 (addon Extra)"));
    CHECK(Logged("interface: script around-addon run after load 4 (addon Extra)"));
    CHECK(!Logged("interface: script after-both run after load 4 (addon Extra)"));
    CHECK(Logged("interface: script before-game run before load 5 (game)") && Logged("interface: script after-both run after load 5 (game)"));

    // The fake wxl.lua plays a global function: its arguments, its results, its error.
    {
        CHECK(fake::ui::g_luaApi.RegisterFunction("WXL_Check_Double", &Double) == 1);
        CHECK(fake::ui::g_luaApi.RegisterFunction(nullptr, &Double) == 0 && fake::ui::g_luaApi.RegisterFunction("WXL_Check_None", nullptr) == 0);
        std::vector<fake::ui::Value> results;
        CHECK(fake::ui::Call("WXL_Check_Double", { fake::ui::Number(21) }, &results));
        CHECK(results.size() == 1 && results[0].type == 3 && results[0].number == 42);
        CHECK(Logged("lua: WXL_Check_Double(21) = 42"));
        CHECK(!fake::ui::Call("WXL_Check_Double", { fake::ui::String("x") }));
        CHECK(Logged("lua: WXL_Check_Double(\"x\") raised: a number is expected"));
        CHECK(!fake::ui::Call("WXL_Check_Missing"));
        // The count is of the whole stack, and a negative index reads from the top, as in both hosts.
        CHECK(fake::ui::g_luaApi.RegisterFunction("WXL_Check_Stack", &Stack) == 1);
        CHECK(fake::ui::Call("WXL_Check_Stack", { fake::ui::Number(1), fake::ui::Boolean(true) }));
        CHECK(g_countAfterPush == 3 && g_typeOfTop == 4 && g_typeUnder == 1 && g_typeBelowAll == -1);
        // The registry holds 256 functions; a name it has is still replaced when it is full.
        {
            const size_t held = fake::ui::g_functions.size();
            for (size_t i = held; i < 256; ++i)
                CHECK(fake::ui::g_luaApi.RegisterFunction(("WXL_Check_Fill" + std::to_string(i)).c_str(), &Double) == 1);
            CHECK(fake::ui::g_luaApi.RegisterFunction("WXL_Check_OneTooMany", &Double) == 0);
            CHECK(fake::ui::g_luaApi.RegisterFunction("WXL_Check_Double", &Double) == 1 && fake::ui::g_functions.size() == 256);
        }
    }

    // The files of the interface and its end: a table that stops before them, as on a client without them, is not read past its end.
    {
        CHECK(!ui->CanLoadFiles() && Code(ui->OnClose([] {})) == Error::Unsupported);
        const Result<uint32_t> none = ui->LoadFiles({ "Interface\\A.lua" });
        CHECK(!none && none.Code() == Error::Unsupported);

        static WXL_InterfaceApi table = fake::ui::g_interfaceApi;
        table.structSize              = offsetof(WXL_InterfaceApi, OnClose); // half of the two is none of them
        table.LoadFiles               = [](const char* const* files, uint32_t count, const char* addon, uint32_t* failed) -> int {
            g_files.clear();
            for (uint32_t i = 0; i < count; ++i) g_files += std::string(files[i]) + ";";
            g_files += addon ? addon : "-";
            if (g_loads) *failed = 2;
            return g_loads ? WXL_OK : WXL_E_DENIED;
        };
        table.OnClose = [](uint32_t where, WXL_InterfaceCloseFn handler, void* user) -> int {
            if (where != WXL_INTERFACE_GLUE) return WXL_E_INVALID_ARGUMENT;
            handler(user, where);
            return WXL_OK;
        };
        const Interface whole(&table);
        CHECK(!whole.CanLoadFiles() && !whole.LoadFiles({ "Interface\\A.lua" }) && g_files.empty());
        table.structSize = sizeof table;
        Result<uint32_t> loaded = whole.LoadFiles({ "Interface\\A.lua", "Interface\\B.xml" }, "Name");
        CHECK(whole.CanLoadFiles() && loaded && *loaded == 2 && g_files == "Interface\\A.lua;Interface\\B.xml;Name");
        const std::vector<const char*> list = { "Interface\\C.lua" };
        CHECK(whole.LoadFiles(list) && g_files == "Interface\\C.lua;-");
        g_loads = false;
        loaded  = whole.LoadFiles(list);
        CHECK(!loaded && loaded.Code() == Error::Denied);
        CHECK(whole.OnClose([] { ++g_closed; }) && g_closed == 1);
    }
    CHECK(fake::g_refused.empty());

    std::printf("%d failure(s)\n", g_failures);
    ExitProcess(g_failures ? 1 : 0); // the SDK's statics still reach the fake core at exit
}
