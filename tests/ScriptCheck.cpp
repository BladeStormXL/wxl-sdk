// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-script-check.exe: Interface::AddFunction and AddType, ScriptCall, Widget, ScriptFunction and ScriptObject over the
// fake script service.

#include "FakeCore.hpp"
#include "FakeInterface.hpp"
#include "FakeScript.hpp"

#include "wxl/Interface.hpp"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    namespace fs = fake::script;
    using fake::ui::Value;

    Error Code(const Result<void>& result) { return result ? Error{} : result.Code(); }

    int g_destroyed = 0;
    struct Counted
    {
        ~Counted() { ++g_destroyed; }
    };

    ScriptFunction g_kept;
    Widget         g_widget;
    int            g_ran = 0;
    std::string    g_ranAs;

    Value Fn(const char* name, const std::string& taint = "", bool raises = false)
    {
        return fs::FunctionValue(
            name,
            [raises](const std::vector<Value>&) {
                ++g_ran;
                g_ranAs = fs::g_taint;
                return !raises;
            },
            taint);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));
    fake::Publish(WXL_INTERFACE_API_NAME, WXL_INTERFACE_API_VERSION, const_cast<WXL_InterfaceApi*>(&fake::ui::g_interfaceApi));
    Service<Interface> ui;
    CHECK(ui);
    if (!ui) return 1;

    // A core without the service, then one whose table ends before the last member: an error, and nothing is called.
    CHECK(Code(ui->AddFunction("Check_None", [](ScriptCall& call) { return call.Return(); })) == Error::Unsupported);
    static WXL_ScriptApi older = fs::g_api;
    older.structSize           = offsetof(WXL_ScriptApi, FunctionDrop);
    older.AddFunction          = [](const char*, WXL_ScriptFn) -> int {
        std::printf("FAIL a table that is too short was called\n");
        ++g_failures;
        return WXL_OK;
    };
    fake::Publish(WXL_SCRIPT_API_NAME, WXL_SCRIPT_API_VERSION, &older);
    CHECK(Code(ui->AddFunction("Check_Older", [](ScriptCall& call) { return call.Return(); })) == Error::Unsupported);
    fake::g_services.pop_back();
    fs::Publish();

    // ---- 600 functions, and one replaced ------------------------------------------------------------------------
    for (int i = 0; i < 600; ++i)
    {
        const std::string name = "Check_Many" + std::to_string(i);
        CHECK(ui->AddFunction(name.c_str(), [](ScriptCall& call) { return call.Return(call.Number(1) + 1); }));
    }
    std::vector<Value> results;
    CHECK(fs::Run("Check_Many599", { fake::ui::Number(41) }, &results) && results.size() == 1 && results[0].number == 42);
    CHECK(fs::g_added.size() == 600);
    CHECK(ui->AddFunction("Check_Many0", [](ScriptCall& call) { return call.Return("replaced"); }));
    CHECK(fs::g_added.size() == 600);
    CHECK(fs::Run("Check_Many0", {}, &results) && results.size() == 1 && results[0].text == "replaced");
    CHECK(Code(ui->AddFunction("", [](ScriptCall& call) { return call.Return(); })) == Error::InvalidArgument);

    // ---- values of every kind, and wrong types read as empty ---------------------------------------------------
    CHECK(ui->AddFunction("Check_Values", [](ScriptCall& call) {
        const Counted counted; // alive at the Return
        if (call.Count() != 4) return call.Fail("four values are expected");
        // Each is read as every type: only its own answers.
        const bool empty = call.Text(1).empty() && !call.Bool(1) && call.Number(2) == 0 && !call.Bool(2) &&
                           call.Number(3) == 0 && call.Text(3).empty() && !call.Widget(1) && !call.Widget(2) &&
                           !call.Function(1) && !call.Function(4) && call.Type(5) == -1 && call.Number(5) == 0 &&
                           call.Number(0) == 0 && call.IsNil(4) && call.IsNil(9);
        return call.Return(call.Number(1), std::string(call.Text(2)) + "!", call.Bool(3), nullptr, empty,
                           std::string_view("a\0b", 3), static_cast<const char*>(nullptr), 7u);
    }));
    g_destroyed = 0;
    CHECK(fs::Run("Check_Values", { fake::ui::Number(3), fake::ui::String("three"), fake::ui::Boolean(true), fake::ui::Nil() },
                  &results));
    CHECK(g_destroyed == 1);
    CHECK(results.size() == 8 && results[0].number == 3 && results[1].text == "three!" && results[2].type == 1 &&
          results[2].number == 1 && results[3].type == 0 && results[4].type == 1 && results[4].number == 1 &&
          results[5].text == std::string("a\0b", 3) && results[6].type == 0 && results[7].number == 7);
    // A number given as a string is a string: not read as a number.
    CHECK(fs::Run("Check_Values", { fake::ui::String("3"), fake::ui::Number(4), fake::ui::Number(1), fake::ui::Nil() }, &results));
    CHECK(results.size() == 8 && results[0].number == 0 && results[1].text == "!" && results[2].number == 0);

    // ---- Fail with an object alive: its destructor runs, then the script gets the error ----------------------
    std::string error;
    g_destroyed = 0;
    CHECK(!fs::Run("Check_Values", {}, nullptr, "", &error));
    CHECK(error == "four values are expected" && g_destroyed == 1);

    // ---- a widget: reads, its end, another one made after it, a reload -----------------------------------------
    CHECK(ui->AddFunction("Check_Widget", [](ScriptCall& call) {
        g_widget = call.Widget(1);
        if (!g_widget) return call.Fail("a widget is expected");
        const auto box = g_widget.Rect();
        return call.Return(g_widget.Name(), g_widget.Type(), g_widget.Parent(), g_widget.Shown(), g_widget.Visible(),
                           box ? box->width : -1.0f, g_widget.Scale(), g_widget.Alpha(), g_widget.Is("frame"));
    }));
    const WXL_Widget parent = fs::Make("CheckParent");
    const WXL_Widget button = fs::Make("CheckButton", "Button", parent);
    fs::Find(button)->width = 120;
    fs::Find(button)->alpha = 0.5f;
    fs::Find(parent)->shown = false;
    CHECK(fs::Run("Check_Widget", { fs::WidgetValue(button) }, &results));
    CHECK(results.size() == 9 && results[0].text == "CheckButton" && results[1].text == "Button" &&
          results[2].widget == parent && results[3].number == 1 && results[4].number == 0 && results[5].number == 120 &&
          results[6].number == 1 && results[7].number == 0.5 && results[8].number == 1);
    CHECK(g_widget && g_widget.Alive() && g_widget.Id() == button);
    CHECK(!fs::Run("Check_Widget", { fake::ui::Table() }, nullptr, "", &error) && error == "a widget is expected");
    CHECK(!fs::Run("Check_Widget", { fake::ui::Number(double(button)) }, nullptr, "", &error));

    // The rectangle's layout destroys the widget asked: no rectangle, and a dead handle afterwards.
    fs::Find(button)->layout = [button] { fs::Destroy(button); };
    Widget kept              = g_widget;
    CHECK(!kept.Rect());
    CHECK(!kept && !kept.Alive());
    // Every read of a dead handle is empty, and another widget made afterwards is another handle.
    const WXL_Widget next = fs::Make("CheckButton", "Button", parent);
    CHECK(next != button);
    CHECK(kept.Name().empty() && kept.Type().empty() && !kept.Parent() && !kept.Shown() && !kept.Visible() &&
          kept.Scale() == 0 && kept.Alpha() == 0 && !kept.Is("Button") && !kept.Rect());
    // A dead widget given back to a script is nil.
    CHECK(ui->AddFunction("Check_Back", [](ScriptCall& call) { return call.Return(g_widget, call.Widget(1)); }));
    CHECK(fs::Run("Check_Back", { fs::WidgetValue(next) }, &results));
    CHECK(results.size() == 2 && results[0].type == 0 && results[1].widget == next);
    // Across a reload.
    CHECK(fs::Run("Check_Widget", { fs::WidgetValue(next) }));
    CHECK(g_widget);
    fs::Reload();
    CHECK(!g_widget && g_widget.Name().empty());
    CHECK(!Widget() && Widget().Type().empty() && !Widget().Rect());

    // ---- kept functions ----------------------------------------------------------------------------------------
    CHECK(ui->AddFunction("Check_Keep", [](ScriptCall& call) {
        g_kept = call.Function(1);
        return call.Return(g_kept.Alive(), call.Secure());
    }));
    CHECK(!g_kept && !g_kept.Call());

    // A function of the client's own code, kept from the client's own code: it runs with the security in place.
    CHECK(fs::Run("Check_Keep", { Fn("own") }, &results) && results[0].number == 1 && results[1].number == 1);
    g_ran = 0;
    CHECK(g_kept.Call(1, "two", true, nullptr) && g_ran == 1 && g_ranAs.empty());
    fs::g_taint = "Caller";
    CHECK(g_kept.Call() && g_ran == 2 && g_ranAs == "Caller" && fs::g_taint == "Caller");
    fs::g_taint.clear();

    // A function an addon wrote, called from the client's own code: it runs as the addon's, and the caller's
    // security is put back, after an error too.
    CHECK(fs::Run("Check_Keep", { Fn("theirs", "Addon") }, &results) && results[1].number == 1);
    CHECK(g_kept.Call() && g_ran == 3 && g_ranAs == "Addon" && fs::g_taint.empty());
    fs::g_taint = "Other";
    CHECK(g_kept.Call() && g_ranAs == "Addon" && fs::g_taint == "Other");
    fs::g_taint.clear();
    CHECK(fs::Run("Check_Keep", { Fn("raises", "Addon", true) }));
    const uint32_t errors = fs::g_errors;
    CHECK(!g_kept.Call() && fs::g_errors == errors + 1 && fs::g_taint.empty() && g_ranAs == "Addon");

    // A function of the client's own code handed over by an addon runs as the addon's.
    CHECK(fs::Run("Check_Keep", { Fn("handed") }, &results, "Addon") && results[1].number == 0);
    CHECK(g_kept.Call() && g_ranAs == "Addon" && fs::g_taint.empty());

    // Kept, dropped, called.
    CHECK(fs::Run("Check_Keep", { Fn("dropped") }));
    g_ran = 0;
    g_kept.Drop();
    CHECK(!g_kept && !g_kept.Call() && g_ran == 0);

    // One that drops itself while it runs: it runs to its end, once.
    g_ran = 0;
    CHECK(fs::Run("Check_Keep", { fs::FunctionValue("selfish", [](const std::vector<Value>&) {
                                     g_kept.Drop();
                                     ++g_ran;
                                     return true;
                                 }) }));
    CHECK(g_kept.Call() && g_ran == 1);
    CHECK(!g_kept && !g_kept.Call() && g_ran == 1);

    // Moved: one owner, and the function is let go once.
    CHECK(fs::Run("Check_Keep", { Fn("moved") }));
    {
        ScriptFunction taken = std::move(g_kept);
        CHECK(taken && !g_kept);
        g_ran = 0;
        CHECK(taken.Call() && g_ran == 1);
    }
    CHECK(fs::g_kept.back().dropped);

    // After a reload it is empty.
    CHECK(fs::Run("Check_Keep", { Fn("reloaded") }));
    CHECK(g_kept);
    fs::Reload();
    g_ran = 0;
    CHECK(!g_kept && !g_kept.Call() && g_ran == 0);
    g_kept.Drop();

    // ---- objects: a type with methods, an object held, given to scripts, collected, ended by a reload ----------
    struct Timer
    {
        int  left      = 0;
        bool cancelled = false;
        ~Timer() { ++g_destroyed; }
    };
    static ScriptType<Timer>   timers;
    static ScriptObject<Timer> held;
    timers = ui->AddType<Timer>("timer",
                                ScriptMethod("Cancel", [](Timer& t, ScriptCall& call) {
                                    t.cancelled = true;
                                    return call.Return();
                                }),
                                ScriptMethod("Left", [](Timer& t, ScriptCall& call) { return call.Return(t.left, call.Count()); }),
                                ScriptMethod("Drop", [](Timer&, ScriptCall& call) {
                                    const Counted counted;
                                    held.Release(); // its own object: it goes on to the method's end
                                    return call.Fail("dropped");
                                }));
    CHECK(timers && !ui->AddType<Timer>("timer2"));
    CHECK(ui->AddFunction("C_Check.NewTimer", [](ScriptCall& call) {
        held = timers.New(Timer{ static_cast<int>(call.Number(1)) });
        return call.Return(held, held);
    }));
    CHECK(ui->AddFunction("C_Check.Same", [](ScriptCall& call) { return call.Return(call.Object<Timer>(1) == held, held); }));
    CHECK(Code(ui->AddFunction("C_Check.A.B", [](ScriptCall& call) { return call.Return(); })) == Error::InvalidArgument);
    CHECK(Code(ui->AddFunction(".B", [](ScriptCall& call) { return call.Return(); })) == Error::InvalidArgument);
    CHECK(Code(ui->AddFunction("A.", [](ScriptCall& call) { return call.Return(); })) == Error::InvalidArgument);
    g_destroyed = 0;
    CHECK(fs::Run("C_Check.NewTimer", { fake::ui::Number(7) }, &results) && results.size() == 2);
    const Value first = results[0];
    CHECK(first.type == 7 && first.object && results[1].object == first.object && held && held->left == 7);
    CHECK(fs::Run("timer:Left", { first, fake::ui::Number(1) }, &results) && results[0].number == 7 && results[1].number == 2);
    CHECK(fs::Run("timer:Cancel", { first }) && held->cancelled);
    // A method on a table, on nothing, on a number: the usage, and the extension is not entered.
    held->cancelled = false;
    CHECK(!fs::Run("timer:Cancel", { fake::ui::Table() }, nullptr, "", &error) && error == "Usage: timer:Cancel()");
    CHECK(!fs::Run("timer:Cancel", {}, nullptr, "", &error) && !fs::Run("timer:Cancel", { fake::ui::Number(1) }) && !held->cancelled);
    CHECK(fs::Run("C_Check.Same", { first }, &results) && results[0].number == 1 && results[1].object == first.object);
    CHECK(fs::Run("C_Check.Same", { fake::ui::Table() }, &results) && results[0].number == 0);
    // Held by the extension alone it survives a collection; held by a script alone too; by nobody, it ends once,
    // and its C++ object is destroyed from the frame.
    CHECK(fs::Collect() == 0 && held);
    fs::Keep(first);
    {
        ScriptObject<Timer> copy = held;
        held.Release();
        CHECK(fs::Collect() == 0 && copy && copy->left == 7);
    }
    CHECK(fs::Collect() == 0 && fs::ObjectAlive(first.object) && g_destroyed == 1); // the Timer given to New, moved from
    fs::Forget(first);
    CHECK(fs::Collect() == 1 && !fs::ObjectAlive(first.object) && g_destroyed == 1);
    CHECK(!fs::Run("timer:Cancel", { first }, nullptr, "", &error) && error == "Usage: timer:Cancel()");
    fs::Frame();
    fs::Frame();
    CHECK(g_destroyed == 2 && fs::Collect() == 0);
    // A method that releases its own object and fails with a destructor alive: the object lives to the method's end.
    CHECK(fs::Run("C_Check.NewTimer", { fake::ui::Number(1) }, &results));
    g_destroyed = 0;
    CHECK(!fs::Run("timer:Drop", { results[0] }, nullptr, "", &error) && error == "dropped" && g_destroyed == 1 && !held.Id());
    CHECK(fs::Collect() == 1);
    fs::Frame();
    CHECK(g_destroyed == 2);
    // A reload ends an object that is held: the handle is false, and a dead object given back is nil.
    CHECK(fs::Run("C_Check.NewTimer", { fake::ui::Number(3) }, &results));
    const Value reloaded = results[0];
    fs::Reload();
    CHECK(!held && held.Id() && held.Get() && held->left == 3);
    CHECK(fs::Run("C_Check.Same", { reloaded }, &results) && results[0].number == 0 && results[1].type == 0);
    g_destroyed = 0;
    fs::Frame();
    CHECK(g_destroyed == 1 && !held.Get());
    held.Release();

    for (const std::string& why : fake::g_refused)
    {
        std::printf("FAIL refused: %s\n", why.c_str());
        ++g_failures;
    }
    std::printf("%d failure(s)\n", g_failures);
    ExitProcess(g_failures == 0 ? 0 : 1);
}
