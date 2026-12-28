// SPDX-License-Identifier: GPL-3.0-or-later
// A fake wxl.interface, and the part of wxl.lua a global function and an event's arguments need. There is no Lua
// behind them: values go to a small stack, a script is recorded as run, and every step is a line of the fake core's
// log, under the tags "interface" and "lua".

#pragma once

#include "FakeCore.hpp"

#include "wxl/abi/Interface.h"
#include "wxl/abi/Lua.h"

#include <cctype>
#include <csetjmp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

namespace fake::ui
{
    /// A value on the stack. `type` is the Lua type WXL_LuaApi::Type answers.
    struct Value
    {
        int                type   = 0; // 0 nil, 1 boolean, 3 number, 4 string, 5 table; 2, 6, 7, 8: a kind with no content
        double             number = 0;
        std::string        text;   // a string's bytes, a zero byte included
        std::vector<Value> fields; // a table's pairs: a key, its value, the next key, its value
        uint64_t           widget   = 0; // a table that is a widget: its handle (FakeScript.hpp)
        uint64_t           object   = 0; // a userdata that is a script object: its number (FakeScript.hpp)
        int                function = 0; // a function: its number (FakeScript.hpp)
        uint64_t           identity = 0; // a table a script holds as one value, when a test tells two apart (FakeScript.hpp)
    };

    inline Value Nil() { return {}; }
    inline Value Boolean(bool value) { return { 1, value ? 1.0 : 0.0, {}, {} }; }
    inline Value Number(double value) { return { 3, value, {}, {} }; }
    inline Value String(const char* value) { return { 4, 0, value ? value : "", {} }; }
    /// A string by its bytes: Bytes(std::string("a\0b", 3)).
    inline Value Bytes(std::string bytes) { return { 4, 0, std::move(bytes), {} }; }
    /// A value of a kind with no content: 2 light userdata, 6 function, 7 userdata, 8 thread.
    inline Value Opaque(int type) { return { type, 0, {}, {} }; }

    inline bool SameKey(const Value& a, const Value& b)
    {
        return a.type == b.type && a.number == b.number && a.text == b.text && a.type != 5;
    }

    /// Sets table[key] = value as Lua does: a nil value takes the pair away, a key the table has gets the new value.
    inline void Set(Value& table, const Value& key, const Value& value)
    {
        for (size_t i = 0; i + 1 < table.fields.size(); i += 2)
            if (SameKey(table.fields[i], key))
            {
                if (value.type != 0) table.fields[i + 1] = value;
                else table.fields.erase(table.fields.begin() + ptrdiff_t(i), table.fields.begin() + ptrdiff_t(i) + 2);
                return;
            }
        if (value.type == 0) return;
        table.fields.push_back(key);
        table.fields.push_back(value);
    }

    /// A table of pairs, each a key then its value: Table({ String("name"), Number(1), Number(1), Boolean(true) }).
    inline Value Table(const std::vector<Value>& pairs = {})
    {
        Value table{ 5, 0, {}, {} };
        for (size_t i = 0; i + 1 < pairs.size(); i += 2) Set(table, pairs[i], pairs[i + 1]);
        return table;
    }

    /// A table whose keys are 1 to n; a nil item leaves a hole.
    inline Value Array(const std::vector<Value>& items)
    {
        Value table{ 5, 0, {}, {} };
        for (size_t i = 0; i < items.size(); ++i) Set(table, Number(double(i + 1)), items[i]);
        return table;
    }

    /// A value as the log shows it: 3, "three", true, nil, {1, 2, key=1, [true]=2}, a zero byte of a string as \0.
    inline std::string Show(const Value& value)
    {
        char number[40];
        switch (value.type)
        {
        case 0: return "nil";
        case 1: return value.number != 0 ? "true" : "false";
        case 3: std::snprintf(number, sizeof number, "%.14g", value.number); return number;
        case 4:
        {
            std::string text = "\"";
            for (const char c : value.text)
                if (c) text += c;
                else text += "\\0";
            return text + "\"";
        }
        case 5:
        {
            if (value.widget) return "<widget " + std::to_string(value.widget) + ">";
            // The keys that count up from 1 are left out, as in a table constructor.
            std::string text;
            double      next = 1;
            for (size_t i = 0; i + 1 < value.fields.size(); i += 2)
            {
                const Value& key = value.fields[i];
                if (i) text += ", ";
                if (key.type == 3 && key.number == next) ++next;
                else if (key.type == 4) text += key.text + "=";
                else text += "[" + Show(key) + "]=";
                text += Show(value.fields[i + 1]);
            }
            return "{" + text + "}";
        }
        case 6:
            if (value.function) return "<function " + std::to_string(value.function) + ">";
            [[fallthrough]];
        default: return "<type " + std::to_string(value.type) + ">";
        }
    }

    inline std::string Show(const std::vector<Value>& values, size_t from = 0)
    {
        std::string text;
        for (size_t i = from; i < values.size(); ++i) text += (i > from ? ", " : "") + Show(values[i]);
        return text;
    }

    /// What the functions of wxl.lua get as `state`: the arguments first, then what was pushed. A push leaves the
    /// values under it where they are, as a string read from one of them expects.
    struct State
    {
        std::deque<Value> stack;
        size_t            args = 0;
        std::string       error;
        std::jmp_buf      jump    = {};
        bool              guarded = false;
        bool              secure  = true; // the code that runs is the client's own, not an addon's
    };

    struct Function
    {
        std::string     name;
        WXL_LuaFunction fn;
    };

    struct Event
    {
        std::string name;
        uint32_t    where;
        bool        ready; // the interface in place has it
    };

    struct Script
    {
        std::string name, source;
        uint32_t    where, when;
    };

    struct Handler
    {
        uint32_t            where;
        WXL_InterfaceLoadFn fn;
        void*               user;
    };

    inline std::vector<Function> g_functions;
    inline std::vector<Event>    g_events;   // the event's number is its index plus one
    inline std::vector<Script>   g_scripts;
    inline std::vector<Handler>  g_handlers;
    inline uint32_t              g_inPlace = 0; // WXL_INTERFACE_GLUE or _GAME once one was loaded
    inline uint32_t              g_loads   = 0;
    inline State*                g_running = nullptr; // the state of the script function or of the push that runs

    template <class... A>
    void Trace(const char* tag, const char* format, A... args)
    {
        fake::Log(WXL_LOG_INFO, tag, format, args...);
    }

    inline const char* Screen(uint32_t where)
    {
        switch (where)
        {
        case WXL_INTERFACE_GLUE: return "glue";
        case WXL_INTERFACE_GAME: return "game";
        case WXL_INTERFACE_ADDON: return "addon";
        case WXL_INTERFACE_GLUE | WXL_INTERFACE_GAME: return "glue+game";
        default: return where ? "several" : "none";
        }
    }

// A jump that only puts the registers back, as the client's Lua does: no frame is unwound, no destructor runs.
#if defined(WXL_ARCH_X64)
#define WXL_FAKE_SETJMP(buffer) _setjmp((buffer), nullptr)
#else
#define WXL_FAKE_SETJMP(buffer) setjmp(buffer)
#endif

    /// Runs body() up to the point where it called Error, as a protected call would: false when it did.
    template <class F>
    [[gnu::noinline]] bool Protected(State& state, F&& body)
    {
        state.guarded = true;
        if (WXL_FAKE_SETJMP(state.jump) == 0)
        {
            body();
            state.guarded = false;
            return true;
        }
        state.guarded = false;
        return false;
    }

    // --- wxl.lua ---------------------------------------------------------------------------------------
    inline State& Of(void* state) { return *static_cast<State*>(state); }

    /// One-based, or from the top when negative, as Lua's own indexes.
    inline const Value* At(void* state, int index)
    {
        const State& s = Of(state);
        if (index < 0) index = int(s.stack.size()) + index + 1;
        return index >= 1 && size_t(index) <= s.stack.size() ? &s.stack[size_t(index) - 1] : nullptr;
    }

    inline int __cdecl RegisterFunction(const char* name, WXL_LuaFunction fn)
    {
        if (!name || !*name || !fn || std::string(name).size() > 63) return 0;
        for (Function& f : g_functions)
            if (f.name == name)
            {
                f.fn = fn;
                return 1;
            }
        if (g_functions.size() == 256) return 0; // a full registry
        g_functions.push_back({ name, fn });
        Trace("lua", "function %s", name);
        return 1;
    }

    inline int __cdecl RegisterSettings(const WXL_SettingsSet*)
    {
        fake::g_refused.push_back("wxl.lua: the fake host has no settings sets");
        return 0;
    }

    /// The values on the function's stack, as lua_gettop: what it pushed is counted with its arguments.
    inline int __cdecl ArgCount(void* state) { return int(Of(state).stack.size()); }
    inline int __cdecl Type(void* state, int index)
    {
        const Value* v = At(state, index);
        return v ? v->type : -1;
    }
    inline double __cdecl ToNumber(void* state, int index)
    {
        const Value* v = At(state, index);
        if (!v) return 0;
        return v->type == 4 ? std::strtod(v->text.c_str(), nullptr) : v->number;
    }
    inline const char* __cdecl ToString(void* state, int index)
    {
        State& s = Of(state);
        if (index < 0) index = int(s.stack.size()) + index + 1;
        if (index < 1 || size_t(index) > s.stack.size()) return nullptr;
        Value& v = s.stack[size_t(index) - 1];
        if (v.type == 3) v.text = Show(v); // as Lua does, the number becomes its text
        return v.type == 3 || v.type == 4 ? v.text.c_str() : nullptr;
    }
    inline int __cdecl ToBoolean(void* state, int index)
    {
        const Value* v = At(state, index);
        return v && v->type != 0 && !(v->type == 1 && v->number == 0);
    }

    inline void __cdecl PushNil(void* state) { Of(state).stack.push_back(Nil()); }
    inline void __cdecl PushNumber(void* state, double value) { Of(state).stack.push_back(Number(value)); }
    inline void __cdecl PushString(void* state, const char* value) { Of(state).stack.push_back(String(value)); }
    inline void __cdecl PushBoolean(void* state, int value) { Of(state).stack.push_back(Boolean(value != 0)); }
    inline void __cdecl NewTable(void* state) { Of(state).stack.push_back(Table()); }

    inline void SetField(void* state, const char* key, const Value& value)
    {
        State& s = Of(state);
        if (s.stack.empty() || s.stack.back().type != 5 || !key)
        {
            fake::g_refused.push_back("wxl.lua: a field set with no table at the top of the stack");
            return;
        }
        Set(s.stack.back(), String(key), value);
    }
    inline void __cdecl SetFieldNumber(void* state, const char* key, double value) { SetField(state, key, Number(value)); }
    inline void __cdecl SetFieldString(void* state, const char* key, const char* value) { SetField(state, key, String(value)); }
    inline void __cdecl SetFieldBoolean(void* state, const char* key, int value) { SetField(state, key, Boolean(value != 0)); }

    inline void __cdecl Error(void* state, const char* message)
    {
        State& s = Of(state);
        s.error  = message ? message : "";
        if (!s.guarded)
        {
            std::printf("FAIL wxl.lua Error outside a script call: %s\n", s.error.c_str());
            std::fflush(stdout);
            std::_Exit(3);
        }
        std::longjmp(s.jump, 1);
    }

    inline const WXL_LuaApi g_luaApi = { sizeof(WXL_LuaApi), WXL_LUA_API_VERSION, &RegisterFunction, &RegisterSettings,
                                         &ArgCount,          &Type,               &ToNumber,         &ToString,
                                         &ToBoolean,         &PushNil,            &PushNumber,       &PushString,
                                         &PushBoolean,       &NewTable,           &SetFieldNumber,   &SetFieldString,
                                         &SetFieldBoolean,   &Error };

    /// Calls a global function an extension added, as a script would; false for an unknown one or a script error.
    /// What it answered is in `results`, and in the log. `secure` false: the caller is an addon's code.
    inline bool Call(const std::string& name, const std::vector<Value>& args = {}, std::vector<Value>* results = nullptr,
                     bool secure = true)
    {
        WXL_LuaFunction fn = nullptr;
        for (const Function& f : g_functions)
            if (f.name == name) fn = f.fn;
        const std::string call = name + "(" + Show(args) + ")" + (secure ? "" : " from an addon");
        if (!fn)
        {
            Trace("lua", "%s: no such function", call.c_str());
            return false;
        }
        static State state; // static, as `count` is: a call that ends in an error jumps back, and finds them as they were
        state = State{};
        state.stack.assign(args.begin(), args.end());
        state.args   = args.size();
        state.secure = secure;
        static int count;
        count = 0;
        static State* outer; // static too: read after the jump back
        outer            = g_running;
        g_running        = &state;
        const bool ended = Protected(state, [fn] { count = fn(&state); });
        g_running        = outer;
        if (!ended)
        {
            Trace("lua", "%s raised: %s", call.c_str(), state.error.c_str());
            return false;
        }
        const size_t pushed = state.stack.size() - state.args;
        if (count < 0 || size_t(count) > pushed)
        {
            fake::g_refused.push_back(call + ": answered more results than it pushed");
            return false;
        }
        std::vector<Value> answered(state.stack.end() - count, state.stack.end());
        Trace("lua", "%s = %s", call.c_str(), count ? Show(answered).c_str() : "nothing");
        if (results) *results = answered;
        return true;
    }

    // --- wxl.interface ---------------------------------------------------------------------------------
    inline bool Screens(uint32_t where, uint32_t allowed) { return where && !(where & ~allowed); }

    inline bool SameEvent(const std::string& a, const char* b)
    {
        size_t i = 0;
        for (; i < a.size() && b[i]; ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return i == a.size() && !b[i];
    }

    inline int __cdecl AddEvent(const char* name, uint32_t where, WXL_InterfaceEvent* out)
    {
        if (!name || !*name || std::string(name).size() > WXL_INTERFACE_MAX_EVENT_NAME || !out ||
            !Screens(where, WXL_INTERFACE_GLUE | WXL_INTERFACE_GAME))
            return WXL_E_INVALID_ARGUMENT;
        for (size_t i = 0; i < g_events.size(); ++i)
            if (SameEvent(g_events[i].name, name)) // the client compares event names without case
            {
                g_events[i].where |= where;
                *out = WXL_InterfaceEvent(i + 1);
                return WXL_OK;
            }
        // An interface built before the call has the event from its next load on.
        g_events.push_back({ name, where, false });
        *out = WXL_InterfaceEvent(g_events.size());
        Trace("interface", "event %s declared for %s", name, Screen(where));
        return WXL_OK;
    }

    inline Event* FindEvent(WXL_InterfaceEvent event)
    {
        return event >= 1 && event <= g_events.size() ? &g_events[event - 1] : nullptr;
    }

    inline int __cdecl EventReady(WXL_InterfaceEvent event)
    {
        const Event* e = FindEvent(event);
        return e && e->ready;
    }

    inline int __cdecl Signal(WXL_InterfaceEvent event, WXL_PushArguments push, void* user)
    {
        const Event* found = FindEvent(event);
        if (!found) return WXL_E_INVALID_ARGUMENT;
        static const Event* e; // static, as `state` and `count` are: a push that ends in an error jumps back, and finds them
        e = found;
        if (!e->ready)
        {
            Trace("interface", "%s not raised: the interface in place (%s) does not have it", e->name.c_str(),
                  Screen(g_inPlace));
            return WXL_E_NOT_FOUND;
        }
        static State state;
        static int   count;
        state = State{};
        count = 0;
        static State* outer;
        outer            = g_running;
        g_running        = &state;
        const bool ended = !push || Protected(state, [push, user] { count = push(user, &state); });
        g_running        = outer;
        if (!ended)
        {
            Trace("interface", "%s not raised, its arguments raised: %s", e->name.c_str(), state.error.c_str());
            return WXL_E_INVALID_ARGUMENT;
        }
        if (count < 0 || size_t(count) > state.stack.size())
        {
            fake::g_refused.push_back(e->name + ": the push answered more arguments than it pushed");
            return WXL_E_INVALID_ARGUMENT;
        }
        const std::string args = Show(std::vector<Value>(state.stack.end() - count, state.stack.end()));
        Trace("interface", "%s raised in %s%s%s", e->name.c_str(), Screen(g_inPlace), count ? ": " : "", args.c_str());
        return WXL_OK;
    }

    inline int __cdecl AddScript(const char* name, const char* source, uint32_t where, uint32_t when)
    {
        // An empty chunk name is taken, as the core takes it.
        if (!name || !source || !Screens(where, WXL_INTERFACE_GLUE | WXL_INTERFACE_GAME | WXL_INTERFACE_ADDON) ||
            !Screens(when, WXL_INTERFACE_BEFORE_LOAD | WXL_INTERFACE_AFTER_LOAD))
            return WXL_E_INVALID_ARGUMENT;
        g_scripts.push_back({ name, source, where, when });
        return WXL_OK;
    }

    inline int __cdecl OnLoad(uint32_t where, WXL_InterfaceLoadFn handler, void* user)
    {
        if (!handler || !Screens(where, WXL_INTERFACE_GLUE | WXL_INTERFACE_GAME | WXL_INTERFACE_ADDON))
            return WXL_E_INVALID_ARGUMENT;
        g_handlers.push_back({ where, handler, user });
        return WXL_OK;
    }

    /// As the 32-bit core's: it ends before LoadFiles.
    inline const WXL_InterfaceApi g_interfaceApi = { offsetof(WXL_InterfaceApi, LoadFiles), WXL_INTERFACE_API_VERSION, &AddEvent,
                                                     &EventReady,              &Signal,                   &AddScript,
                                                     &OnLoad,                  nullptr,                   nullptr };

    /// One moment of a load: the handlers, then the scripts.
    inline void Moment(const WXL_InterfaceLoad& load, const std::string& what)
    {
        const char* when = load.when == WXL_INTERFACE_BEFORE_LOAD ? "before" : "after";
        for (size_t i = 0; i < g_handlers.size(); ++i)
            if (g_handlers[i].where & load.where) g_handlers[i].fn(g_handlers[i].user, &load);
        for (size_t i = 0; i < g_scripts.size(); ++i)
            if ((g_scripts[i].where & load.where) && (g_scripts[i].when & load.when))
                Trace("interface", "script %s run %s load %u (%s)", g_scripts[i].name.c_str(), when, g_loads,
                      what.c_str());
    }

    /// Plays one interface load: WXL_INTERFACE_GLUE, _GAME (a /reload is one more) or _ADDON with the addon's name.
    /// A glue or game load builds the interface anew: it has the events declared for it so far.
    inline void Load(uint32_t where, const char* addon = nullptr)
    {
        ++g_loads;
        std::string what = Screen(where), toc = "Interface\\FrameXML\\FrameXML.toc";
        if (where == WXL_INTERFACE_GLUE) toc = "Interface\\GlueXML\\GlueXML.toc";
        if (where == WXL_INTERFACE_ADDON)
        {
            const std::string name = addon ? addon : "";
            what += " " + name;
            toc = "Interface\\AddOns\\" + name + "\\" + name + ".toc";
        }
        else
        {
            g_inPlace = where;
            for (Event& e : g_events) e.ready = (e.where & where) != 0;
        }
        WXL_InterfaceLoad load{ sizeof(WXL_InterfaceLoad), where, WXL_INTERFACE_BEFORE_LOAD, toc.c_str(),
                                where == WXL_INTERFACE_ADDON ? addon : nullptr };
        Trace("interface", "load %u starts: %s", g_loads, what.c_str());
        Moment(load, what);
        load.when = WXL_INTERFACE_AFTER_LOAD;
        Trace("interface", "load %u is over: %s", g_loads, what.c_str());
        Moment(load, what);
    }

    /// Publishes both services on the fake core.
    inline void PublishServices()
    {
        fake::Publish(WXL_LUA_API_NAME, WXL_LUA_API_VERSION, const_cast<WXL_LuaApi*>(&g_luaApi));
        fake::Publish(WXL_INTERFACE_API_NAME, WXL_INTERFACE_API_VERSION, const_cast<WXL_InterfaceApi*>(&g_interfaceApi));
    }

    /// Forgets everything, the published services excepted: a check starts each case from nothing.
    inline void Reset()
    {
        g_functions.clear();
        g_events.clear();
        g_scripts.clear();
        g_handlers.clear();
        g_inPlace = 0;
        g_loads   = 0;
        g_running = nullptr;
    }
}
