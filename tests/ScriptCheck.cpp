// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-script-check.exe: Interface::AddFunction and AddType, ScriptCall, Widget, ScriptFunction and ScriptObject over the
// fake script service.

#include "FakeCore.hpp"
#include "FakeInterface.hpp"
#include "FakeScript.hpp"

#include "wxl/Interface.hpp"

#include <windows.h>

#include <cstdio>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    namespace fs = fake::script;
    using fake::ui::Value;

    template <class T>
    Error Code(const Result<T>& result) { return result ? Error{} : result.Code(); }

    int g_destroyed = 0;
    struct Counted
    {
        ~Counted() { ++g_destroyed; }
    };

    ScriptFunction g_kept;
    ScriptFunction g_heard;         // what Check_Hear keeps, for Is and Forward
    std::vector<Value> g_got;       // what the function forwarded to was given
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

    // A core published before FunctionIs and FunctionForward: everything else is served, the query says so, Is and
    // Forward answer false and neither member is read.
    static WXL_ScriptApi table = fs::g_api;
    table.structSize           = offsetof(WXL_ScriptApi, FunctionIs);
    table.FunctionIs           = [](WXL_KeptFunction, WXL_ScriptCall*, int) -> int {
        std::printf("FAIL FunctionIs of a table that ends before it was called\n");
        ++g_failures;
        return 1;
    };
    table.FunctionForward = [](WXL_KeptFunction, const WXL_ScriptValue*, uint32_t, WXL_ScriptCall*, int) -> int {
        std::printf("FAIL FunctionForward of a table that ends before it was called\n");
        ++g_failures;
        return 1;
    };
    fake::Publish(WXL_SCRIPT_API_NAME, WXL_SCRIPT_API_VERSION, &table);
    CHECK(ui->AddFunction("Check_Hear", [](ScriptCall& call) {
        g_heard = call.Function(1);
        return call.Return(g_heard.Alive(), g_heard.Is(call, 1), g_heard.Forward(call, 1), g_heard.Call(1));
    }));
    CHECK(!ScriptFunction::CanForward());
    {
        std::vector<Value> answered;
        g_ran = 0;
        CHECK(fs::Run("Check_Hear", { Fn("before") }, &answered) && answered.size() == 4 && answered[0].number == 1 &&
              answered[1].number == 0 && answered[2].number == 0 && answered[3].number == 1 && g_ran == 1);
        g_heard.Drop();
        g_ran = 0;
    }
    // A core published before GlobalText: the query says so, the text is absent and the member is not read.
    table.structSize = offsetof(WXL_ScriptApi, GlobalText);
    table.GlobalText = [](WXL_ScriptCall*, const char*, char*, uint32_t, uint32_t*) -> int {
        std::printf("FAIL GlobalText of a table that ends before it was called\n");
        ++g_failures;
        return 1;
    };
    CHECK(ScriptFunction::CanForward() && !ScriptCall::CanReturnTables());
    fs::g_globals["CHECK_TEXT"] = { fake::ui::String("there"), "" };
    CHECK(ui->AddFunction("Check_Text", [](ScriptCall& call) {
        const std::optional<std::string> text = call.GlobalText(std::string(call.Text(1)).c_str());
        return call.Return(text.has_value(), text.value_or("none"), call.Secure());
    }));
    {
        std::vector<Value> answered;
        CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_TEXT") }, &answered) && answered.size() == 3 &&
              answered[0].number == 0 && answered[1].text == "none");
    }
    // A core published before FunctionCallOwn: the query says so, CallOwn answers false and the member is not read.
    table.structSize      = offsetof(WXL_ScriptApi, FunctionCallOwn);
    table.GlobalText      = fs::g_api.GlobalText;
    table.FunctionCallOwn = [](WXL_KeptFunction, const WXL_ScriptValue*, uint32_t) -> int {
        std::printf("FAIL FunctionCallOwn of a table that ends before it was called\n");
        ++g_failures;
        return 1;
    };
    CHECK(ScriptCall::CanReturnTables() && !ScriptFunction::CanCallOwn());
    CHECK(ui->AddFunction("Check_Own", [](ScriptCall& call) {
        g_heard = call.Function(1);
        return call.Return(g_heard.CallOwn(), g_heard.CallOwn(1, "two"));
    }));
    {
        std::vector<Value> answered;
        g_ran = 0;
        CHECK(fs::Run("Check_Own", { Fn("before") }, &answered) && answered.size() == 2 && answered[0].number == 0 &&
              answered[1].number == 0 && g_ran == 0);
        g_heard.Drop();
    }
    // The same table, whole from here on.
    table                 = fs::g_api;
    CHECK(ScriptFunction::CanForward() && ScriptFunction::CanCallOwn());

    // The mouse and the login tooltip: a table that stops before them, as on a client without them, tells none.
    {
        CHECK(!Widget::CanTellMouse() && Widget::UnderMouse().Id() == 0 && Code(ui->LoginTooltip(true)) == Error::Unsupported);
        static int asked   = -1;
        table.MouseFocus   = []() -> WXL_Widget { return 77; };
        table.LoginTooltip = [](int on) -> int { return asked = on, on ? WXL_OK : WXL_E_DENIED; };
        table.structSize   = offsetof(WXL_ScriptApi, LoginTooltip); // half of the two is none of them
        CHECK(!Widget::CanTellMouse() && Widget::UnderMouse().Id() == 0 && Code(ui->LoginTooltip(true)) == Error::Unsupported && asked == -1);
        table.structSize = sizeof table;
        CHECK(Widget::CanTellMouse() && Widget::UnderMouse().Id() == 77 && ui->LoginTooltip(true) && asked == 1);
        CHECK(Code(ui->LoginTooltip(false)) == Error::Denied && asked == 0);
        table = fs::g_api;
    }

    // The tooltips and the end of a widget: each group only when the table holds it.
    {
        static WXL_Widget heard = 0;
        static void(__cdecl* told)(void*, WXL_Widget) = nullptr;
        const auto        sized = [&] { return Code(ui->OnTooltipSized([](Widget tooltip) { heard = tooltip.Id(); })); };
        const auto        ended = [&] { return Code(ui->OnWidgetEnd([](Widget widget) { heard = widget.Id() + 1000; })); };
        const Widget      tooltip(&table, 5);
        const auto        absent = [&] { return tooltip.TooltipLine(1).Id() == 0 && sized() == Error::Unsupported; };
        CHECK(absent() && ended() == Error::Unsupported);
        table.TooltipLine    = [](WXL_Widget of, uint32_t line, int right) -> WXL_Widget { return of * 100 + line * 10 + right; };
        table.OnTooltipSized = [](void(__cdecl* fn)(void*, WXL_Widget), void*) -> int { return told = fn, WXL_OK; };
        table.OnWidgetEnd    = [](void(__cdecl* fn)(void*, WXL_Widget), void*) -> int { return told = fn, fn ? WXL_OK : WXL_E_DENIED; };
        table.structSize     = offsetof(WXL_ScriptApi, OnTooltipSized); // half of the two is none of them
        CHECK(absent() && ended() == Error::Unsupported && !told);
        table.structSize = offsetof(WXL_ScriptApi, OnWidgetEnd);
        CHECK(tooltip.TooltipLine(3).Id() == 530 && tooltip.TooltipLine(3, true).Id() == 531 && Widget().TooltipLine(1).Id() == 0);
        CHECK(ended() == Error::Unsupported && !told && sized() == Error{} && told);
        told(nullptr, 7);
        CHECK(heard == 7);
        table.structSize = sizeof table;
        CHECK(ended() == Error{});
        told(nullptr, 7);
        CHECK(heard == 1007);
        table = fs::g_api;
    }

    // The models of a window: only when the table holds both.
    {
        static WXL_Widget      asked   = 0;
        static uint32_t        display = 0;
        static WXL_ModelOutfit worn    = {};
        static bool            dressed = false;
        static int             answer  = WXL_OK;
        const Widget           frame(&table, 5);
        const ModelOutfit outfit =
            ModelOutfit(49, 5, 1, 8).Look(1, 2, 3, 4, 6).Item(WXL_OUTFIT_HEAD, 101).Item(WXL_OUTFIT_TABARD, 111).Item(WXL_OUTFIT_ITEMS, 7);
        const auto             all    = [&](Error error) {
            return Code(frame.ShowDisplay(49)) == error && Code(frame.Dress(outfit)) == error && Code(frame.Undress()) == error;
        };
        CHECK(all(Error::Unsupported) && !Widget::CanDress());
        table.ModelDisplay = [](WXL_Widget of, uint32_t number) -> int { return asked = of, display = number, answer; };
        table.ModelOutfit  = [](WXL_Widget of, const WXL_ModelOutfit* given) -> int {
            asked = of, dressed = given != nullptr;
            if (given) worn = *given;
            return answer;
        };
        table.structSize = offsetof(WXL_ScriptApi, ModelOutfit); // half of the two is none of them
        CHECK(all(Error::Unsupported) && !Widget::CanDress() && !asked);
        table.structSize = sizeof table;
        CHECK(Widget::CanDress() && frame.ShowDisplay(49) && asked == 5 && display == 49 && frame.ShowDisplay(0) && display == 0);
        CHECK(frame.Dress(outfit) && dressed && worn.structSize == sizeof worn && worn.display == 49 && worn.race == 5 && worn.sex == 1 &&
              worn.classId == 8);
        CHECK(worn.skin == 1 && worn.face == 2 && worn.hairStyle == 3 && worn.hairColour == 4 && worn.facialHair == 6);
        for (uint32_t i = 0; i < WXL_OUTFIT_ITEMS; ++i) CHECK(worn.items[i] == (i == 0 ? 101u : i == 10 ? 111u : 0u));
        CHECK(frame.Undress() && !dressed);
        answer = WXL_E_DENIED, asked = 0;
        CHECK(all(Error::Denied) && asked == 5);
        asked = 0;
        CHECK(Code(Widget().ShowDisplay(49)) == Error::Denied && Code(Widget().Dress(outfit)) == Error::Denied &&
              Code(Widget().Undress()) == Error::Denied && !asked);

        // What was given, of a table that has it.
        static WXL_ModelGiven said = {};
        table.ModelGiven           = [](WXL_Widget of, WXL_ModelGiven* given) -> int {
            if (given->structSize != sizeof *given) return WXL_E_INVALID_ARGUMENT;
            return asked = of, *given = said, answer;
        };
        answer = WXL_OK, said = { sizeof said, 49, 1, 50, 0 };
        auto given = frame.Given();
        CHECK(given && asked == 5 && given->display == 49 && given->displayOwn && given->outfit == 50 && !given->outfitOwn);
        said  = { sizeof said, 0, 0, 51, 1 };
        given = frame.Given();
        CHECK(given && given->display == 0 && !given->displayOwn && given->outfit == 51 && given->outfitOwn);
        answer = WXL_E_DENIED, asked = 0;
        CHECK(Code(frame.Given()) == Error::Denied && asked == 5);
        asked = 0;
        CHECK(Code(Widget().Given()) == Error::Denied);
        table.structSize = offsetof(WXL_ScriptApi, ModelGiven);
        CHECK(Code(frame.Given()) == Error::Unsupported && Widget::CanDress() && !asked);
        table = fs::g_api;
    }

    // A model that stays, the mouse and the script types: only when the table holds them all.
    {
        static std::string said;
        static int         answer = WXL_OK;
        static WXL_Widget  heard  = 0;
        static void(__cdecl* ready)(void*, WXL_Widget)                  = nullptr;
        static void(__cdecl* button)(void*, WXL_Widget, uint32_t, int) = nullptr;
        const Widget frame(&table, 5);
        const auto all = [&](Error error)
        {
            return Code(frame.Animate(69)) == error && Code(frame.Stand()) == error && Code(frame.KeepModel()) == error &&
                   Code(ui->OnModelReady([](Widget model) { heard = model.Id(); })) == error &&
                   Code(ui->OnMouseButton([](Widget on, uint32_t which, bool down)
                                          { heard = on.Id() * 100 + which * 10 + (down ? 1 : 0); })) == error &&
                   Code(ui->AddScriptType("Model", "OnLoaded")) == error;
        };
        CHECK(all(Error::Unsupported) && !Widget::CanAnimate() && !frame.ThumbHeld() && !frame.RunScript("OnLoaded", 1));
        table.ModelAnimation = [](WXL_Widget of, int32_t animation, int32_t variation) -> int {
            return said = std::to_string(of) + " " + std::to_string(animation) + " " + std::to_string(variation), answer;
        };
        table.ModelKeep = [](WXL_Widget of, int on) -> int { return said = std::to_string(of) + " kept " + std::to_string(on), answer; };
        table.OnModelReady  = [](void(__cdecl* fn)(void*, WXL_Widget), void*) -> int { return ready = fn, answer; };
        table.OnMouseButton = [](void(__cdecl* fn)(void*, WXL_Widget, uint32_t, int), void*) -> int { return button = fn, answer; };
        table.SliderHeld    = [](WXL_Widget of) -> int { return of == 5; };
        table.DeclareScript = [](const char* kind, const char* name, const char* arguments) -> int {
            return said = std::string(kind) + " " + name + " " + arguments, answer;
        };
        table.RunScript = [](WXL_Widget of, const char* name, const WXL_ScriptValue* values, uint32_t count) -> int {
            said = std::to_string(of) + " " + name + " " + std::to_string(count);
            for (uint32_t i = 0; i < count; ++i) said += " " + std::to_string(values[i].type);
            return answer == WXL_OK;
        };
        table.structSize = offsetof(WXL_ScriptApi, RunScript); // without the last there is none of them
        CHECK(all(Error::Unsupported) && !Widget::CanAnimate() && !frame.ThumbHeld() && !frame.RunScript("OnLoaded") && said.empty() &&
              !ready);
        table.structSize = sizeof table;
        CHECK(Widget::CanAnimate() && all(Error{}) && said == "Model OnLoaded self");
        CHECK(frame.Animate(69, 2) && said == "5 69 2" && frame.Animate(4) && said == "5 4 -1" && frame.Stand() && said == "5 -1 -1");
        CHECK(frame.KeepModel() && said == "5 kept 1" && frame.KeepModel(false) && said == "5 kept 0");
        CHECK(ui->AddScriptType("Frame", "OnStirred", "self,x,y") && said == "Frame OnStirred self,x,y");
        CHECK(frame.ThumbHeld() && !Widget(&table, 6).ThumbHeld() && !Widget().ThumbHeld());
        ready(nullptr, 7);
        CHECK(heard == 7);
        button(nullptr, 7, 3, 1);
        CHECK(heard == 731);
        button(nullptr, 0, 5, 0);
        CHECK(heard == 50);
        CHECK(frame.RunScript("OnStirred") && said == "5 OnStirred 0" && frame.RunScript("OnStirred", 1.5, "text", true, nullptr, frame) &&
              said == "5 OnStirred 5 3 4 1 0 100");
        answer = WXL_E_DENIED;
        CHECK(all(Error::Denied) && !frame.RunScript("OnStirred"));
        said.clear();
        CHECK(Code(Widget().Animate(1)) == Error::Denied && Code(Widget().KeepModel()) == Error::Denied &&
              !Widget().RunScript("OnStirred") && said.empty());
        table = fs::g_api;
    }

    // The mouse past a frame: only when the table has it, and its three answers.
    {
        static uint32_t asked[3];
        static int      answer = WXL_MOUSE_DONE;
        const Widget    frame(&table, 5);
        CHECK(!Widget::CanLetMousePast() && frame.LetMousePast(1) == MousePast::Refused);
        table.MousePast = [](WXL_Widget of, uint32_t flags, uint32_t buttons) -> int {
            return asked[0] = uint32_t(of), asked[1] = flags, asked[2] = buttons, answer;
        };
        table.structSize = offsetof(WXL_ScriptApi, MousePast);
        CHECK(Widget::CanAnimate() && !Widget::CanLetMousePast() && frame.LetMousePast(1) == MousePast::Refused && !asked[0]);
        table.structSize = sizeof table;
        CHECK(Widget::CanLetMousePast() && frame.LetMousePast(WXL_MOUSE_NO_CLICKS, 5) == MousePast::Done && asked[0] == 5 &&
              asked[1] == 2 && asked[2] == 5);
        answer = WXL_MOUSE_BLOCKED;
        CHECK(frame.LetMousePast(0) == MousePast::Blocked && !asked[1] && !asked[2]);
        asked[0] = 0;
        CHECK(Widget().LetMousePast(1) == MousePast::Refused && !asked[0]);
        table = fs::g_api;
    }

    // ---- 600 functions, and one replaced ------------------------------------------------------------------------
    for (int i = 0; i < 600; ++i)
    {
        const std::string name = "Check_Many" + std::to_string(i);
        CHECK(ui->AddFunction(name.c_str(), [](ScriptCall& call) { return call.Return(call.Number(1) + 1); }));
    }
    std::vector<Value> results;
    CHECK(fs::Run("Check_Many599", { fake::ui::Number(41) }, &results) && results.size() == 1 && results[0].number == 42);
    CHECK(fs::g_added.size() == 603); // and Check_Hear, Check_Text, Check_Own
    CHECK(ui->AddFunction("Check_Many0", [](ScriptCall& call) { return call.Return("replaced"); }));
    CHECK(fs::g_added.size() == 603); // and Check_Hear, Check_Text, Check_Own
    CHECK(fs::Run("Check_Many0", {}, &results) && results.size() == 1 && results[0].text == "replaced");
    CHECK(Code(ui->AddFunction("", [](ScriptCall& call) { return call.Return(); })) == Error::InvalidArgument);
    // The longest name, a table's with its dot included, and one character more.
    const std::string longest = "C_Check." + std::string(WXL_SCRIPT_MAX_NAME - 8, 'n'), longer = longest + "n";
    CHECK(WXL_SCRIPT_MAX_NAME == 127 && longest.size() == 127 && ui->AddFunction(longest.c_str(), [](ScriptCall& call) { return call.Return("long"); }));
    CHECK(fs::Run(longest.c_str(), {}, &results) && results.size() == 1 && results[0].text == "long");
    CHECK(Code(ui->AddFunction(longer.c_str(), [](ScriptCall& call) { return call.Return(); })) == Error::InvalidArgument);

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

    // CallOwn: the client's own function runs as the client's own whoever leads to it, the addon's as the addon's, and
    // the caller's security is put back, after an error too.
    CHECK(fs::Run("Check_Keep", { Fn("own") }));
    fs::g_taint = "Caller";
    g_ran       = 0;
    CHECK(g_kept.CallOwn() && g_ranAs.empty() && g_kept.CallOwn(1, "two", true, nullptr) && g_ran == 2 && g_ranAs.empty() &&
          fs::g_taint == "Caller");
    CHECK(fs::Run("Check_Keep", { Fn("theirs", "Addon") }) && g_kept.CallOwn() && g_ranAs == "Addon" && fs::g_taint == "Caller");
    fs::g_taint.clear();
    CHECK(fs::Run("Check_Keep", { Fn("raises", "", true) }));
    fs::g_taint = "Caller";
    CHECK(!g_kept.CallOwn() && g_ranAs.empty() && fs::g_taint == "Caller");
    fs::g_taint.clear();
    CHECK(!ScriptFunction().CallOwn());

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

    // ---- Is and Forward ----------------------------------------------------------------------------------------
    const auto noting = [](const char* name, const std::string& taint = "", bool raises = false) {
        return fs::FunctionValue(
            name,
            [raises](const std::vector<Value>& args) {
                ++g_ran;
                g_ranAs = fs::g_taint;
                g_got   = args;
                return !raises;
            },
            taint);
    };
    CHECK(ui->AddFunction("Check_Is", [](ScriptCall& call) {
        return call.Return(g_heard.Is(call, 1), g_heard.Is(call, 2), g_heard.Is(call, 0), g_heard.Is(call, 9), call.Secure());
    }));
    // Check_Tell(word, ...): the function kept hears nil, then what follows the word, twice; the call is as it was.
    CHECK(ui->AddFunction("Check_Tell", [](ScriptCall& call) {
        const int  before = call.Count();
        const bool once   = g_heard.Forward(call, 2, nullptr);
        const bool twice  = g_heard.Forward(call, 2, "again", 7);
        return call.Return(once, twice, call.Count() == before, std::string(call.Text(1)), g_heard.Forward(call, 0),
                           g_heard.Forward(call, -3));
    }));
    CHECK(ui->AddFunction("Check_Past", [](ScriptCall& call) { return call.Return(g_heard.Forward(call, call.Count() + 1, 5)); }));
    {
        // The same function, another closure of the same code, a callable table, another table that holds the same.
        const Value one = noting("one"), other = noting("one");
        const Value box = fs::Callable("box", [](const std::vector<Value>& args) {
            ++g_ran;
            g_got = args;
            return true;
        });
        Value twin    = box;
        twin.identity = box.identity + 1000;
        CHECK(!g_heard.Is(ScriptCall(detail::ScriptApi(), nullptr), 1)); // an empty function is nothing
        CHECK(fs::Run("Check_Hear", { one }, &results) && results[0].number == 1 && results[1].number == 1);
        CHECK(fs::Run("Check_Is", { one, other }, &results) && results[0].number == 1 && results[1].number == 0 &&
              results[2].number == 0 && results[3].number == 0);
        CHECK(fs::Run("Check_Is", { box, fake::ui::Table() }, &results) && results[0].number == 0 && results[1].number == 0);
        // Compared by an addon's code and by the client's own: the answer is the same, and so is the caller.
        CHECK(fs::Run("Check_Is", { other, one }, &results, "Addon") && results[1].number == 1 && results[4].number == 0);
        CHECK(fs::g_taint.empty());
        // A table without `__call` is not kept; one with it is, and is itself only.
        g_heard.Drop();
        CHECK(fs::Run("Check_Hear", { fake::ui::Table() }, &results) && results[0].number == 0 && !g_heard);
        CHECK(fs::Run("Check_Hear", { box }, &results) && results[0].number == 1 && results[1].number == 1);
        CHECK(fs::Run("Check_Is", { box, twin }, &results) && results[0].number == 1 && results[1].number == 0);
        g_ran = 0;
        CHECK(fs::Run("Check_Tell", { fake::ui::String("word"), fake::ui::Number(1) }, &results) && g_ran == 2 &&
              g_got.size() == 3 && g_got[2].number == 1);

        // 0, 1 and 20 arguments, nil in the middle and at the end, a table that arrives as the same table.
        CHECK(fs::Run("Check_Hear", { one }));
        g_ran = 0;
        CHECK(fs::Run("Check_Tell", { fake::ui::String("word") }, &results) && results.size() == 6);
        CHECK(results[0].number == 1 && results[1].number == 1 && results[2].number == 1 && results[3].text == "word" &&
              results[4].number == 0 && results[5].number == 0 && g_ran == 2);
        CHECK(g_got.size() == 2 && g_got[0].text == "again" && g_got[1].number == 7);
        std::vector<Value> many = { fake::ui::String("word"), fake::ui::Number(1), fake::ui::Nil(), box, fake::ui::Nil() };
        CHECK(fs::Run("Check_Tell", many, &results) && g_got.size() == 6 && g_got[2].number == 1 && g_got[3].type == 0 &&
              g_got[4].type == 5 && g_got[4].identity == box.identity && g_got[5].type == 0);
        many.assign(21, fake::ui::Number(4));
        many[0] = fake::ui::String("word");
        CHECK(fs::Run("Check_Tell", many, &results) && g_got.size() == 22 && g_got[21].number == 4);
        // Past the last argument: none is passed, and the function is called.
        g_ran = 0;
        CHECK(fs::Run("Check_Past", { fake::ui::Number(1), fake::ui::Number(2) }, &results) && results[0].number == 1 &&
              g_ran == 1 && g_got.size() == 1 && g_got[0].number == 5);

        // A value an addon made, in a call of the client's own code: the function runs as that addon's, and the
        // caller is as before. One kept with a security of its own runs under it whatever the arguments are.
        CHECK(fs::Run("Check_Tell", { fake::ui::String("word"), fake::ui::String("tainted:Their") }, &results));
        CHECK(g_ranAs == "Their" && fs::g_taint.empty());
        CHECK(fs::Run("Check_Hear", { noting("theirs", "Addon") }));
        CHECK(fs::Run("Check_Tell", { fake::ui::String("word"), fake::ui::String("tainted:Their") }, &results));
        CHECK(g_ranAs == "Addon" && fs::g_taint.empty());
        // One that raises between two that do not: the error goes to the error handler, each call has its answer.
        CHECK(fs::Run("Check_Hear", { noting("raises", "", true) }));
        const uint32_t raised = fs::g_errors;
        CHECK(fs::Run("Check_Tell", { fake::ui::String("word") }, &results) && results[0].number == 0 && results[1].number == 0 &&
              fs::g_errors == raised + 2);
        // Dropped, and across a reload: nothing is called.
        CHECK(fs::Run("Check_Hear", { one }));
        fs::Reload();
        g_ran = 0;
        CHECK(fs::Run("Check_Tell", { fake::ui::String("word") }, &results) && results[0].number == 0 && g_ran == 0);
        CHECK(fs::Run("Check_Is", { one, one }, &results) && results[0].number == 0);
        g_heard.Drop();
    }

    // ---- a table as a value ------------------------------------------------------------------------------------
    CHECK(ScriptCall::CanReturnTables());
    CHECK(ui->AddFunction("Check_Tables", [](ScriptCall& call) {
        LuaList first, second, open, none, plain;
        first.BeginTable().Key("name").String(std::string_view("a\0b", 3)).Key("in").BeginTable().Number(4).Number(8).EndTable().EndTable();
        second.BeginTable().EndTable();
        open.BeginTable().Number(1);
        plain.String("alone");
        ScriptResult result = call.Return(first, 7, second, open, none, plain);
        first.Clear(); // copied by the Return
        return result;
    }));
    CHECK(fs::Run("Check_Tables", {}, &results) && results.size() == 6);
    CHECK(fake::ui::Show(results[0]) == fake::ui::Show([] {
              Value table = fake::ui::Table(), in = fake::ui::Table();
              fake::ui::Set(in, fake::ui::Number(1), fake::ui::Number(4));
              fake::ui::Set(in, fake::ui::Number(2), fake::ui::Number(8));
              fake::ui::Set(table, fake::ui::String("name"), fake::ui::Bytes(std::string("a\0b", 3)));
              fake::ui::Set(table, fake::ui::String("in"), in);
              return table;
          }()));
    CHECK(results[1].number == 7 && results[2].type == 5 && results[2].fields.empty() && results[3].type == 0 &&
          results[4].type == 0 && results[5].text == "alone");
    // A key that is NaN: whole for LuaList, refused by the core, nil.
    CHECK(ui->AddFunction("Check_Refused", [](ScriptCall& call) {
        LuaList list;
        list.BeginTable().Key(std::numeric_limits<double>::quiet_NaN()).Number(1).EndTable();
        return call.Return(1, list, 3);
    }));
    CHECK(fs::Run("Check_Refused", {}, &results) && results.size() == 3 && results[1].type == 0 && results[2].number == 3);
    // To a kept function, by Call and by Forward.
    CHECK(ui->AddFunction("Check_TableTo", [](ScriptCall& call) {
        const ScriptFunction heard = call.Function(1);
        LuaList              list;
        list.BeginTable().Number(5).EndTable();
        const bool called = heard.Call(list, 2) && g_got.size() == 2 && g_got[0].type == 5 && g_got[0].fields[1].number == 5;
        return call.Return(called, heard.Forward(call, 2, list));
    }));
    CHECK(fs::Run("Check_TableTo", { noting("table"), fake::ui::Number(9) }, &results) && results[0].number == 1 &&
          results[1].number == 1 && g_got.size() == 2 && g_got[0].type == 5 && g_got[1].number == 9);

    // ---- a text of the interface: present, empty, long, absent, a number, and whose code goes on ----------------
    fs::g_globals["CHECK_EMPTY"]  = { fake::ui::String(""), "" };
    fs::g_globals["CHECK_LONG"]   = { fake::ui::Bytes(std::string(700, 'x')), "" };
    fs::g_globals["CHECK_NUMBER"] = { fake::ui::Number(3), "" };
    fs::g_globals["CHECK_THEIRS"] = { fake::ui::String(","), "Addon" };
    CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_TEXT") }, &results) && results[0].number == 1 &&
          results[1].text == "there" && results[2].number == 1 && fs::g_endedAs.empty());
    CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_EMPTY") }, &results) && results[0].number == 1 && results[1].text.empty());
    CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_LONG") }, &results) && results[1].text == std::string(700, 'x'));
    CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_NUMBER") }, &results) && results[0].number == 0);
    CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_ABSENT") }, &results) && results[0].number == 0 && fs::g_endedAs.empty());
    CHECK(fs::Run("Check_Text", { fake::ui::String("CHECK_THEIRS") }, &results) && results[1].text == "," &&
          results[2].number == 0 && fs::g_endedAs == "Addon" && fs::g_taint.empty());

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

    // ---- a C++ exception out of the extension's code: a fault for the core's guard, and never the end of the process
    struct Bomb
    {
        int  fuse = 0;
        bool ends = false;
        explicit Bomb(int given) : fuse(given)
        {
            if (given < 0) throw given;
        }
        ~Bomb() noexcept(false)
        {
            if (ends) throw 7;
        }
    };
    static ScriptType<Bomb> bombs;
    bombs = ui->AddType<Bomb>("bomb", ScriptMethod("Throw", [](Bomb& b, ScriptCall&) -> ScriptResult {
                                  const Counted counted;
                                  throw b.fuse;
                              }));
    CHECK(bombs && ui->AddFunction("Check_Throw", [](ScriptCall&) -> ScriptResult {
        const Counted counted;
        throw 7;
    }));
    CHECK(ui->AddFunction("Check_ThrowStd", [](ScriptCall& call) -> ScriptResult {
        (void)call.Return("described before");
        throw std::runtime_error("seven");
    }));
    CHECK(ui->AddFunction("Check_Bomb", [](ScriptCall& call) {
        const Counted counted;
        const auto    made = bombs.New(static_cast<int>(call.Number(1)));
        made->ends         = call.Bool(2);
        return call.Return(made);
    }));
    CHECK(ui->AddFunction("Check_Caught", [](ScriptCall& call) {
        try
        {
            (void)bombs.New(-1);
        }
        catch (int thrown)
        {
            return call.Return(thrown);
        }
        return call.Return();
    }));
    // The code the core's guard gets, and what a script then hears, now and at the next call.
    const auto throws = [&](const char* name, const std::vector<Value>& args) {
        g_destroyed    = 0;
        fs::g_disabled = false;
        CHECK(!fs::Run(name, args, nullptr, "", &error) && error == std::string(name) + ": its extension faulted and is disabled");
        CHECK(fake::g_log.back().find("faulted: 0xE06D7363") != std::string::npos && fs::g_disabled);
        CHECK(!fs::Run("Check_Many1", {}, nullptr, "", &error) && error == "Check_Many1: its extension is disabled");
        fs::g_disabled = false;
        CHECK(fs::Run("Check_Many1", { fake::ui::Number(1) }, &results) && results[0].number == 2);
    };
    throws("Check_Throw", {});
    CHECK(g_destroyed == 1); // the function's object ended with the exception
    throws("Check_ThrowStd", {});
    CHECK(fs::Run("Check_Bomb", { fake::ui::Number(5) }, &results) && results[0].type == 7);
    const Value bomb = results[0];
    fs::Keep(bomb);
    throws("bomb:Throw", { bomb });
    CHECK(g_destroyed == 1);
    // A constructor that throws: in New, so in the function that called it, which may catch it.
    const size_t made = fs::g_made.size();
    throws("Check_Bomb", { fake::ui::Number(-1) });
    CHECK(g_destroyed == 1 && fs::g_made.size() == made);
    CHECK(fs::Run("Check_Caught", {}, &results) && results.size() == 1 && results[0].number == -1 && fs::g_made.size() == made);
    // The end of an object, in the frame: the ends due after it are the disabled extension's, and are not called.
    CHECK(fs::Run("Check_Bomb", { fake::ui::Number(1), fake::ui::Boolean(true) }));
    CHECK(fs::Run("Check_Bomb", { fake::ui::Number(2) }));
    CHECK(fs::Collect() == 2);
    fs::Frame();
    CHECK(fs::g_disabled && fake::g_log.back().find("ends") != std::string::npos &&
          fake::g_log[fake::g_log.size() - 2].find("bomb faulted in the end of an object: 0xE06D7363") != std::string::npos);
    fs::g_disabled = false;
    fs::Forget(bomb);
    CHECK(fs::Collect() == 1);
    fs::Frame();
    CHECK(!fs::g_disabled);

    for (const std::string& why : fake::g_refused)
    {
        std::printf("FAIL refused: %s\n", why.c_str());
        ++g_failures;
    }
    std::printf("%d failure(s)\n", g_failures);
    ExitProcess(g_failures == 0 ? 0 : 1);
}
