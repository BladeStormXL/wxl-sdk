// SPDX-License-Identifier: GPL-3.0-or-later
// A fake wxl.script: functions whose result is described, widgets made and destroyed by the test, and script functions
// that are C++ here, each with the addon that wrote it. There is no Lua behind it; the security of the code that runs
// is one name, empty for the client's own. Every step is a line of the fake core's log under the tag "script".

#pragma once

#include "FakeCore.hpp"
#include "FakeInterface.hpp"

#include "wxl/abi/Script.h"

#include <cstring>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace fake::script
{
    using ui::Value;

    /// A widget as the fake knows it. Its handle is its place plus one, never given again.
    struct Object
    {
        std::string              name, type;
        std::vector<std::string> bases;  ///< the types it derives from
        uint64_t                 parent = 0;
        bool                     alive  = true;
        bool                     shown  = true;
        bool                     sized  = true; ///< has a rectangle
        bool                     drawn  = true; ///< has IsShown, IsVisible, GetScale and GetAlpha
        float                    left = 0, bottom = 0, width = 0, height = 0, scale = 1, alpha = 1;
        std::function<void()>    layout; ///< runs when the rectangle is asked, as an OnSizeChanged script would
    };

    /// A script function: what it does with its arguments (false: it raised), and the addon that wrote it ("": the
    /// client's own code).
    struct Function
    {
        std::string                                    name, taint;
        std::function<bool(const std::vector<Value>&)> body;
    };

    struct Kept
    {
        int         function = 0;
        std::string taint;       ///< the addon it runs as; "": the security in place at the call
        uint32_t    interface = 0;
        bool        dropped   = false;
    };

    struct Added
    {
        std::string  name;
        WXL_ScriptFn fn;
    };

    /// One call in progress.
    struct Call
    {
        WXL_ScriptCall     head{ sizeof(WXL_ScriptCall), 0, nullptr };
        ui::State          state; ///< the arguments, for wxl.lua-values
        std::vector<Value> results;
        bool               failed = false;
        std::string        error;
    };

    inline std::deque<Object>   g_objects;
    inline std::deque<Function> g_functions; // a function value holds its place plus one
    inline std::deque<Kept>     g_kept;      // a kept function is its place plus one
    inline std::vector<Added>   g_added;
    inline std::string          g_taint;     // whose code runs: "" for the client's own
    inline uint32_t             g_interface = 1; // one more at each reload
    inline std::string          g_lastError;     // the last script error sent to the error handler
    inline uint32_t             g_errors = 0;

    template <class... A>
    void Trace(const char* format, A... args)
    {
        fake::Log(WXL_LOG_INFO, "script", format, args...);
    }

    inline Object* Find(WXL_Widget widget)
    {
        if (!widget || widget > g_objects.size()) return nullptr;
        Object& object = g_objects[size_t(widget - 1)];
        return object.alive ? &object : nullptr;
    }

    /// Makes a widget and answers its handle.
    inline WXL_Widget Make(const std::string& name, const std::string& type = "Frame", WXL_Widget parent = 0)
    {
        Object object;
        object.name   = name;
        object.type   = type;
        object.parent = parent;
        object.bases  = { "Region" };
        if (type == "Button" || type == "CheckButton") object.bases.push_back("Frame");
        if (type == "CheckButton") object.bases.push_back("Button");
        g_objects.push_back(std::move(object));
        return g_objects.size();
    }

    /// The client destroys the object: its handle answers nothing from here on.
    inline void Destroy(WXL_Widget widget)
    {
        if (Object* object = Find(widget)) object->alive = false;
    }

    /// The value a script holds for a widget, and for a script function.
    inline Value WidgetValue(WXL_Widget widget)
    {
        Value value  = ui::Table();
        value.widget = widget;
        return value;
    }
    inline Value FunctionValue(const std::string& name, std::function<bool(const std::vector<Value>&)> body,
                               const std::string& taint = "")
    {
        g_functions.push_back({ name, taint, std::move(body) });
        Value value    = ui::Opaque(6);
        value.function = int(g_functions.size());
        return value;
    }

    inline bool SameType(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }

    // ---- the table ----------------------------------------------------------------------------------------------
    inline Call&        Of(WXL_ScriptCall* call) { return *reinterpret_cast<Call*>(call); }
    inline const Value* At(WXL_ScriptCall* call, int index)
    {
        const auto& stack = Of(call).state.stack;
        return index >= 1 && size_t(index) <= stack.size() ? &stack[size_t(index) - 1] : nullptr;
    }

    inline int __cdecl AddFunction(const char* name, WXL_ScriptFn fn)
    {
        if (!name || !*name || !fn || std::strlen(name) > WXL_SCRIPT_MAX_NAME) return WXL_E_INVALID_ARGUMENT;
        for (Added& added : g_added)
            if (added.name == name)
            {
                added.fn = fn;
                Trace("function %s replaced", name);
                return WXL_OK;
            }
        g_added.push_back({ name, fn });
        return WXL_OK;
    }

    inline int __cdecl Count(WXL_ScriptCall* call) { return int(Of(call).state.stack.size()); }
    inline int __cdecl Type(WXL_ScriptCall* call, int index)
    {
        const Value* v = At(call, index);
        return v ? v->type : -1;
    }
    inline double __cdecl Number(WXL_ScriptCall* call, int index)
    {
        const Value* v = At(call, index);
        return v && v->type == 3 ? v->number : 0;
    }
    inline int __cdecl Bool(WXL_ScriptCall* call, int index)
    {
        const Value* v = At(call, index);
        return v && v->type == 1 && v->number != 0;
    }
    inline const char* __cdecl Text(WXL_ScriptCall* call, int index, uint32_t* size)
    {
        const Value* v = At(call, index);
        if (size) *size = v && v->type == 4 ? uint32_t(v->text.size()) : 0;
        return v && v->type == 4 ? v->text.c_str() : nullptr;
    }
    inline WXL_Widget __cdecl WidgetOf(WXL_ScriptCall* call, int index)
    {
        const Value* v = At(call, index);
        return v && v->type == 5 && Find(v->widget) ? v->widget : 0;
    }
    inline WXL_KeptFunction __cdecl FunctionOf(WXL_ScriptCall* call, int index)
    {
        const Value* v = At(call, index);
        if (!v || v->type != 6 || v->function < 1 || size_t(v->function) > g_functions.size()) return 0;
        // What an addon wrote is the addon's; what an addon hands over is the addon's too.
        const std::string& own = g_functions[size_t(v->function) - 1].taint;
        g_kept.push_back({ v->function, own.empty() ? g_taint : own, g_interface, false });
        return g_kept.size();
    }
    inline int __cdecl   Secure(WXL_ScriptCall*) { return g_taint.empty(); }
    inline void* __cdecl StateOf(WXL_ScriptCall* call) { return &Of(call).state; }

    inline Value FromScriptValue(const WXL_ScriptValue& value)
    {
        switch (value.type)
        {
        case 1: return ui::Boolean(value.boolean != 0);
        case 3: return ui::Number(value.number);
        case 4: return ui::Bytes(std::string(value.bytes ? value.bytes : "", value.bytes ? value.size : 0));
        case WXL_SCRIPT_WIDGET: return Find(value.widget) ? WidgetValue(value.widget) : ui::Nil();
        default: return ui::Nil();
        }
    }

    inline void __cdecl Return(WXL_ScriptCall* call, const WXL_ScriptValue* values, uint32_t count)
    {
        Call& c  = Of(call);
        c.failed = false;
        c.results.clear();
        for (uint32_t i = 0; values && i < count; ++i) c.results.push_back(FromScriptValue(values[i]));
    }
    inline void __cdecl Fail(WXL_ScriptCall* call, const char* text)
    {
        Call& c  = Of(call);
        c.failed = true;
        c.error  = text ? text : "";
        c.results.clear();
    }

    inline int __cdecl         WidgetAlive(WXL_Widget widget) { return Find(widget) != nullptr; }
    inline const char* __cdecl WidgetType(WXL_Widget widget)
    {
        // The type's name outlives the object, as the client's does: the deque never moves it.
        const Object* object = Find(widget);
        return object ? object->type.c_str() : nullptr;
    }
    inline int __cdecl WidgetIs(WXL_Widget widget, const char* type)
    {
        const Object* object = Find(widget);
        if (!object || !type) return 0;
        if (SameType(object->type, type)) return 1;
        for (const std::string& base : object->bases)
            if (SameType(base, type)) return 1;
        return 0;
    }
    inline uint32_t __cdecl WidgetName(WXL_Widget widget, char* buffer, uint32_t capacity)
    {
        const Object*     object = Find(widget);
        const std::string name   = object ? object->name : std::string();
        if (buffer && capacity)
        {
            const size_t copied = name.size() < capacity ? name.size() : capacity - 1;
            std::memcpy(buffer, name.data(), copied);
            buffer[copied] = '\0';
        }
        return uint32_t(name.size());
    }
    inline WXL_Widget __cdecl WidgetParent(WXL_Widget widget)
    {
        const Object* object = Find(widget);
        return object && Find(object->parent) ? object->parent : 0;
    }
    inline int __cdecl WidgetShown(WXL_Widget widget)
    {
        const Object* object = Find(widget);
        return object && object->drawn && object->shown;
    }
    inline int __cdecl WidgetVisible(WXL_Widget widget)
    {
        for (WXL_Widget at = widget;; )
        {
            const Object* object = Find(at);
            if (!object || !object->drawn || !object->shown) return 0;
            if (!object->parent) return 1;
            at = object->parent;
        }
    }
    inline int __cdecl WidgetRect(WXL_Widget widget, float* left, float* bottom, float* width, float* height)
    {
        Object* object = Find(widget);
        if (!object || !object->sized) return 0;
        // The pending layout: it may destroy the widget asked.
        if (object->layout)
        {
            const std::function<void()> layout = object->layout;
            layout();
            object = Find(widget);
            if (!object) return 0;
        }
        if (left) *left = object->left;
        if (bottom) *bottom = object->bottom;
        if (width) *width = object->width;
        if (height) *height = object->height;
        return 1;
    }
    inline float __cdecl WidgetScale(WXL_Widget widget)
    {
        const Object* object = Find(widget);
        return object && object->drawn ? object->scale : 0.0f;
    }
    inline float __cdecl WidgetAlpha(WXL_Widget widget)
    {
        const Object* object = Find(widget);
        return object && object->drawn ? object->alpha : 0.0f;
    }

    inline Kept* FindKept(WXL_KeptFunction function)
    {
        if (!function || function > g_kept.size()) return nullptr;
        Kept& kept = g_kept[size_t(function - 1)];
        return kept.dropped || kept.interface != g_interface ? nullptr : &kept;
    }
    inline int __cdecl FunctionAlive(WXL_KeptFunction function) { return FindKept(function) != nullptr; }
    inline int __cdecl FunctionCall(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count)
    {
        const Kept* kept = FindKept(function);
        if (!kept) return 0;
        // Copies: the function may drop itself, or reload the interface, while it runs.
        const Function     called = g_functions[size_t(kept->function) - 1];
        const std::string  found  = g_taint;
        std::vector<Value> args;
        for (uint32_t i = 0; values && i < count; ++i) args.push_back(FromScriptValue(values[i]));
        if (!kept->taint.empty()) g_taint = kept->taint;
        Trace("%s(%s) called as %s", called.name.c_str(), ui::Show(args).c_str(),
              g_taint.empty() ? "the client's own code" : g_taint.c_str());
        const bool returned = called.body ? called.body(args) : true;
        g_taint             = found;
        if (!returned)
        {
            ++g_errors;
            g_lastError = called.name;
            Trace("%s raised: to the error handler", called.name.c_str());
        }
        return returned;
    }
    inline void __cdecl FunctionDrop(WXL_KeptFunction function)
    {
        if (function && function <= g_kept.size()) g_kept[size_t(function - 1)].dropped = true;
    }

    inline const WXL_ScriptApi g_api = {
        sizeof(WXL_ScriptApi), WXL_SCRIPT_API_VERSION, &AddFunction,  &Count,       &Type,         &Number,
        &Bool,                 &Text,                  &WidgetOf,     &FunctionOf,  &Secure,       &StateOf,
        &Return,               &Fail,                  &WidgetAlive,  &WidgetType,  &WidgetIs,     &WidgetName,
        &WidgetParent,         &WidgetShown,           &WidgetVisible, &WidgetRect, &WidgetScale,  &WidgetAlpha,
        &FunctionAlive,        &FunctionCall,          &FunctionDrop,
    };

    inline bool Has(const std::string& name)
    {
        for (const Added& added : g_added)
            if (added.name == name) return true;
        return false;
    }

    /// Calls a function an extension added, as a script would: `taint` names the addon whose code calls, "" for the
    /// client's own. False for an unknown function and for a script error, whose text is in `error`.
    inline bool Run(const std::string& name, const std::vector<Value>& args = {}, std::vector<Value>* results = nullptr,
                    const std::string& taint = "", std::string* error = nullptr)
    {
        WXL_ScriptFn fn = nullptr;
        for (const Added& added : g_added)
            if (added.name == name) fn = added.fn;
        const std::string shown = name + "(" + ui::Show(args) + ")" + (taint.empty() ? "" : " from " + taint);
        if (!fn)
        {
            Trace("%s: no such function", shown.c_str());
            return false;
        }
        Call call;
        call.state.stack.assign(args.begin(), args.end());
        call.state.args   = args.size();
        call.state.secure = taint.empty();
        call.head.state   = &call.state;
        const std::string found   = g_taint;
        ui::State* const  running = ui::g_running;
        g_taint                   = taint;
        ui::g_running             = &call.state;
        fn(&call.head);
        ui::g_running = running;
        g_taint       = found;
        // The function has returned, and every object it held is gone: only now is the result the script's.
        if (call.failed)
        {
            Trace("%s raised: %s", shown.c_str(), call.error.c_str());
            if (error) *error = call.error;
            return false;
        }
        Trace("%s = %s", shown.c_str(), call.results.empty() ? "nothing" : ui::Show(call.results).c_str());
        if (results) *results = call.results;
        return true;
    }

    /// The interface is reloaded: every widget ends, and no kept function can be called again.
    inline void Reload()
    {
        for (Object& object : g_objects) object.alive = false;
        ++g_interface;
    }

    inline void Publish()
    {
        fake::Publish(WXL_SCRIPT_API_NAME, WXL_SCRIPT_API_VERSION, const_cast<WXL_ScriptApi*>(&g_api));
    }

    /// Forgets everything but the handles given: a handle of before answers nothing.
    inline void Reset()
    {
        Reload();
        g_added.clear();
        g_taint.clear();
        g_lastError.clear();
        g_errors = 0;
    }
}
