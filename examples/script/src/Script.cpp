// SPDX-License-Identifier: GPL-3.0-or-later
// Script functions from an extension, the same source for the 32-bit and the 64-bit client: a function that takes a
// widget, one that fails with objects alive, one that keeps a script function and calls it at the next frame, and a
// widget followed until the client destroys it, and an object with a method given to the scripts. Each step is a
// numbered line of the log, and a line says WRONG when
// the core did not do what it promises.

#include <wxl/wxl.hpp>

#include <string>

using namespace wxl;

namespace
{
    Service<Interface> ui;
    ScriptFunction     later;    // the function WxlScript_Later was given, until it is called
    Widget             watched;  // the widget WxlScript_Watch was given, until it is gone
    uint32_t           line  = 0;
    uint32_t           wrong = 0;
    int                alive = 0; // objects of Counted that live now

    /// What the scripts get from WxlScript.Counter(): an object with the method Add.
    struct Counter
    {
        int value = 0;
        ~Counter() { --counters; }
        static inline int counters = 0; // how many live now
    };
    ScriptType<Counter>   counterType;
    ScriptObject<Counter> counter; // the last one made, held until it has ended

    /// An object with a destructor, as an author's function is full of.
    struct Counted
    {
        Counted() { ++alive; }
        ~Counted() { --alive; }
        Counted(const Counted&)            = delete;
        Counted& operator=(const Counted&) = delete;
    };

    template <class... A>
    void Step(std::format_string<A...> format, A&&... args)
    {
        Log::Info("#{} {}", ++line, std::format(format, std::forward<A>(args)...));
    }

    template <class... A>
    void Wrong(std::format_string<A...> format, A&&... args)
    {
        ++wrong;
        Log::Error("#{} WRONG {}", ++line, std::format(format, std::forward<A>(args)...));
    }

    // Run after each load of the login screens and of the game interface: it calls the four functions as an addon
    // would. The fake host and the tests call them by themselves.
    constexpr char kTour[] = R"lua(
local frame = CreateFrame("Frame", "WxlScriptFrame", GlueParent or UIParent)
frame:SetWidth(120)
frame:SetHeight(40)
frame:SetPoint("CENTER")
local name, kind, width = WxlScript_Describe(frame)
local sum = WxlScript_Sum(1, 2, 3)
local failed, why = pcall(WxlScript_Sum, 1, "two")
WxlScript_Watch(frame)
local counter = WxlScript.Counter()
counter:Add(2)
local total = counter:Add(3)
WxlScript_Later(function(frames, word)
    local heard = "wxl-script: " .. tostring(name) .. " is a " .. tostring(kind) .. " " .. tostring(width) ..
        " wide, 1+2+3=" .. tostring(sum) .. ", the bad sum said \"" .. tostring(why) .. "\", called " .. tostring(word) ..
        " after " .. tostring(frames) .. " frame(s), a counter at " .. tostring(total)
    if DEFAULT_CHAT_FRAME then DEFAULT_CHAT_FRAME:AddMessage(heard) end
end)
)lua";
}

class ScriptExample : public Extension
{
    uint32_t frames = 0;

    void OnStart() override
    {
        if (!ui)
        {
            Log::Warn("this core has no wxl.interface");
            return;
        }
        // WxlScript_Describe(widget): its name, its type and its width.
        auto added = ui->AddFunction("WxlScript_Describe", [](ScriptCall& call) {
            const Counted counted;
            const Widget  widget = call.Widget(1);
            if (!widget) return call.Fail("a widget is expected");
            const std::string name = widget.Name();
            const auto        box  = widget.Rect(); // the layout may run scripts: the widget may be gone
            if (!widget) return call.Fail("the widget ended while it was measured");
            Step("describe: {} is a {}{}, {} wide, parent {}", name.empty() ? "(no name)" : name, widget.Type(),
                 widget.Is("Frame") ? " (a Frame)" : "", box ? box->width : 0.0f,
                 widget.Parent() ? widget.Parent().Name() : std::string("(none)"));
            return call.Return(name, widget.Type(), box ? box->width : 0.0f);
        });
        if (!added)
        {
            Log::Warn("this core has no wxl.script: {}", added.Message());
            return;
        }
        // WxlScript_Sum(...): the sum of its numbers; a script error for anything else, raised once the function
        // has returned and its objects are gone.
        const auto add = [](const char* name, auto f) {
            if (auto taken = ui->AddFunction(name, f); !taken) Log::Warn("{} is not added: {}", name, taken.Message());
        };
        add("WxlScript_Sum", [](ScriptCall& call) {
            const Counted counted;
            std::string   seen;
            double        sum = 0;
            for (int i = 1; i <= call.Count(); ++i)
            {
                if (call.Type(i) != 3)
                {
                    Step("sum: argument {} is not a number, the call fails with {} object(s) alive", i, alive);
                    return call.Fail("a number is expected at argument " + std::to_string(i));
                }
                sum += call.Number(i);
                seen += (seen.empty() ? "" : "+") + std::format("{}", call.Number(i));
            }
            Step("sum: {} = {}", seen.empty() ? "nothing" : seen, sum);
            return call.Return(sum);
        });
        // WxlScript_Later(function): keeps the function and calls it once, at the next frame.
        add("WxlScript_Later", [](ScriptCall& call) {
            later = call.Function(1);
            if (!later) return call.Fail("a function is expected");
            Step("later: a function kept, given by {}", call.Secure() ? "the client's own code" : "an addon");
            return call.Return();
        });
        // WxlScript_Watch(widget): follows the widget until it is gone.
        add("WxlScript_Watch", [](ScriptCall& call) {
            watched = call.Widget(1);
            if (!watched) return call.Fail("a widget is expected");
            Step("watch: {} followed", watched.Name());
            return call.Return(true);
        });
        // WxlScript.Counter(): a new object, as C_Timer.NewTimer gives one. A script calls counter:Add(n); anything
        // else in place of the object is a script error raised by the core, and Add is not entered.
        counterType = ui->AddType<Counter>("counter", ScriptMethod("Add", [](Counter& self, ScriptCall& call) {
            const Counted counted;
            const int     before = self.value;
            self.value += static_cast<int>(call.Number(2));
            Step("counter: {} + {} = {}", before, call.Number(2), self.value);
            return call.Return(self.value);
        }));
        if (!counterType) Log::Warn("this core, or this client, has no script objects");
        add("WxlScript.Counter", [](ScriptCall& call) {
            counter = counterType.New();
            if (!counter) return call.Fail("no object can be made");
            ++Counter::counters;
            Step("counter: made, {} alive", Counter::counters);
            return call.Return(counter);
        });
        if (auto run = ui->AddScript("wxl-script", kTour, Interface::Glue | Interface::Game, Interface::AfterLoad); !run)
            Log::Warn("no script: {}", run.Message());
        Step("start: five functions and one type added");
    }

    void OnUpdate(float, uint32_t) override
    {
        ++frames;
        if (alive != 0) Wrong("{} object(s) of a script function are still alive at a frame", alive), alive = 0;
        if (watched.Id() && !watched)
        {
            // A handle that no longer answers reads as empty, whatever was made since at its address.
            if (!watched.Name().empty() || !watched.Type().empty() || watched.Rect() || watched.Parent())
                Wrong("a widget that is gone still answers");
            else Step("watch: the widget is gone, its handle answers nothing");
            watched = Widget();
        }
        if (counter.Id() && !counter)
        {
            // Ended by a reload, whatever held it: the core destroys the C++ object from a frame.
            Step("counter: ended");
            counter.Release();
        }
        if (later.Alive())
        {
            ScriptFunction mine = std::move(later); // the function may give another one to WxlScript_Later
            const bool     ran  = mine.Call(frames, "later");
            Step("later: the function was called and {}", ran ? "returned" : "raised a script error");
            mine.Drop();
            if (mine || mine.Call()) Wrong("a function that was dropped can still be called");
        }
    }

    void OnStop() override
    {
        later.Drop();
        counter.Release();
        Log::Info("#{} stop, {} line(s) marked wrong", ++line, wrong);
    }
};

Export<ScriptExample> extension;
