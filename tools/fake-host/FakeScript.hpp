// SPDX-License-Identifier: GPL-3.0-or-later
// A fake wxl.script: functions whose result is described, widgets made and destroyed by the test, and script functions
// that are C++ here, each with the addon that wrote it, and objects whose collection the test runs by hand. There is no
// Lua behind it; the security of the code that runs is one name, empty for the client's own. Every step is a line of the
// fake core's log under the tag "script".

#pragma once

#include "FakeCore.hpp"
#include "FakeInterface.hpp"
#include "FakeLuaValues.hpp"

#include "wxl/abi/Script.h"

#include <cstring>
#include <deque>
#include <functional>
#include <map>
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
        uint64_t    identity = 0; ///< of a callable table: which one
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
    /// A global a script reads by its name, and the addon that wrote it ("": the client's own code).
    struct Global
    {
        Value       value;
        std::string taint;
    };
    inline std::map<std::string, Global> g_globals;
    inline std::string                   g_endedAs; ///< whose code the caller of the last Run went on as
    /// The extension faulted in a function, a method or the end of an object: as in the core, it is not entered any more.
    inline bool g_disabled = false;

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

    /// A table a script can call, as one with `__call` in its metatable: each is another value, whatever it holds.
    inline Value Callable(const std::string& name, std::function<bool(const std::vector<Value>&)> body,
                          const std::string& taint = "")
    {
        static uint64_t last = 0;
        g_functions.push_back({ name, taint, std::move(body) });
        Value value    = ui::Table();
        value.function = int(g_functions.size());
        value.identity = ++last;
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
        // One dot at most, and a name on each side of it.
        const char* const dot = std::strchr(name, '.');
        if (dot && (dot == name || !dot[1] || std::strchr(dot + 1, '.'))) return WXL_E_INVALID_ARGUMENT;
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
        // A function, or a table that can be called.
        if (!v || (v->type != 6 && !(v->type == 5 && v->identity)) || v->function < 1 ||
            size_t(v->function) > g_functions.size())
            return 0;
        // What an addon wrote is the addon's; what an addon hands over is the addon's too.
        const std::string& own = g_functions[size_t(v->function) - 1].taint;
        g_kept.push_back({ v->function, v->identity, own.empty() ? g_taint : own, g_interface, false });
        return g_kept.size();
    }
    inline int __cdecl   Secure(WXL_ScriptCall*) { return g_taint.empty(); }
    inline void* __cdecl StateOf(WXL_ScriptCall* call) { return &Of(call).state; }

    /// Defined with the objects, below.
    inline bool  ObjectIsAlive(uint64_t object);
    inline Value ObjectValueOf(uint64_t object);

    /// The value a list describes; nil, with one line, for a list that is not one whole value.
    inline Value FromList(const WXL_ScriptValue& value)
    {
        const auto*               at  = reinterpret_cast<const WXL_LuaValue*>(value.bytes);
        const WXL_LuaValue* const end = at + (at ? value.size : 0);
        Value                     out;
        if (at && ui::Build(at, end, 1, false, out) && at == end) return out;
        Trace("a table that is not one whole value: nil is passed");
        return ui::Nil();
    }

    inline Value FromScriptValue(const WXL_ScriptValue& value)
    {
        switch (value.type)
        {
        case 1: return ui::Boolean(value.boolean != 0);
        case 3: return ui::Number(value.number);
        case 4: return ui::Bytes(std::string(value.bytes ? value.bytes : "", value.bytes ? value.size : 0));
        case WXL_SCRIPT_WIDGET: return Find(value.handle) ? WidgetValue(value.handle) : ui::Nil();
        case WXL_SCRIPT_OBJECT: return ObjectIsAlive(value.handle) ? ObjectValueOf(value.handle) : ui::Nil();
        case WXL_SCRIPT_TABLE: return FromList(value);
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

    /// The text of a global of g_globals; what an addon wrote has the caller go on as that addon's.
    inline int __cdecl GlobalText(WXL_ScriptCall* call, const char* name, char* buffer, uint32_t capacity, uint32_t* size)
    {
        if (buffer && capacity) buffer[0] = '\0';
        if (size) *size = 0;
        const auto found = g_globals.find(name ? name : "");
        if (!call || !name || found == g_globals.end()) return 0;
        if (!found->second.taint.empty())
        {
            g_taint               = found->second.taint;
            Of(call).state.secure = false;
        }
        const Value& value = found->second.value;
        if (value.type != 4) return 0;
        if (buffer && capacity)
        {
            const size_t copied = value.text.size() < capacity ? value.text.size() : capacity - 1;
            std::memcpy(buffer, value.text.data(), copied);
            buffer[copied] = '\0';
        }
        if (size) *size = uint32_t(value.text.size());
        return 1;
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
    /// A value an addon made, for a test of FunctionForward: the fake has no security in a value, so a text that
    /// starts with "tainted:" stands for one made by the addon named after it.
    inline std::string TaintOf(const Value& value)
    {
        return value.type == 4 && value.text.rfind("tainted:", 0) == 0 ? value.text.substr(8) : std::string();
    }

    inline int CallKept(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count,
                        const std::vector<Value>& forwarded)
    {
        const Kept* kept = FindKept(function);
        if (!kept) return 0;
        // Copies: the function may drop itself, or reload the interface, while it runs.
        const Function     called = g_functions[size_t(kept->function) - 1];
        const std::string  found  = g_taint;
        std::vector<Value> args;
        for (uint32_t i = 0; values && i < count; ++i) args.push_back(FromScriptValue(values[i]));
        // What an argument tells, for a function kept without a security of its own.
        for (const Value& value : forwarded)
        {
            if (kept->taint.empty() && !TaintOf(value).empty()) g_taint = TaintOf(value);
            args.push_back(value);
        }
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
    inline int __cdecl FunctionCall(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count)
    {
        return CallKept(function, values, count, {});
    }
    /// The security of the caller is set aside for the call, and put back after it.
    inline int __cdecl FunctionCallOwn(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count)
    {
        const std::string found = g_taint;
        g_taint.clear();
        const int returned = CallKept(function, values, count, {});
        g_taint            = found;
        return returned;
    }
    inline int __cdecl FunctionIs(WXL_KeptFunction function, WXL_ScriptCall* call, int index)
    {
        const Kept*  kept = FindKept(function);
        const Value* v    = At(call, index);
        if (!kept || !v || v->function != kept->function) return 0;
        return v->type == 6 ? kept->identity == 0 : v->type == 5 && v->identity == kept->identity;
    }
    inline int __cdecl FunctionForward(WXL_KeptFunction function, const WXL_ScriptValue* values, uint32_t count,
                                       WXL_ScriptCall* call, int first)
    {
        if (first < 1 || !call) return 0;
        // Copied before the call: the arguments of `call` stay as they are whatever the function does.
        const auto&        stack = Of(call).state.stack;
        std::vector<Value> forwarded;
        for (size_t i = size_t(first) - 1; i < stack.size(); ++i) forwarded.push_back(stack[i]);
        return CallKept(function, values, count, forwarded);
    }
    inline void __cdecl FunctionDrop(WXL_KeptFunction function)
    {
        if (function && function <= g_kept.size()) g_kept[size_t(function - 1)].dropped = true;
    }

    // ---- objects ------------------------------------------------------------------------------------------------

    /// A type an extension made, and one object of it. An object's number is its place plus one, never given again.
    struct MadeType
    {
        std::string        name;
        std::vector<Added> methods;
        WXL_ObjectEndFn    end = nullptr;
    };
    struct Made
    {
        WXL_ObjectType type    = 0;
        void*          self    = nullptr;
        uint32_t       holds   = 0;     ///< the extension's
        uint32_t       scripts = 0;     ///< how many script values hold it: Keep and Forget
        bool           alive   = true;  ///< it answers
        bool           ended   = false; ///< `end` was called
    };
    inline std::deque<MadeType>    g_types;
    inline std::deque<Made>        g_made;
    inline std::vector<WXL_Object> g_ending; ///< ended, `end` not called yet

    inline Made* FindMade(WXL_Object object)
    {
        return object && object <= g_made.size() ? &g_made[size_t(object - 1)] : nullptr;
    }
    inline Value ObjectValue(WXL_Object object)
    {
        Value value  = ui::Opaque(7);
        value.object = object;
        return value;
    }
    /// A script keeps the value in a variable, and forgets it.
    inline void Keep(const Value& value)
    {
        if (Made* made = FindMade(value.object)) ++made->scripts;
    }
    inline void Forget(const Value& value)
    {
        Made* made = FindMade(value.object);
        if (made && made->scripts) --made->scripts;
    }
    inline void End(WXL_Object object)
    {
        Made* made = FindMade(object);
        if (!made || !made->alive) return;
        made->alive = false;
        g_ending.push_back(object);
    }
    /// A collection: every object nobody holds ends. Answers how many.
    inline uint32_t Collect()
    {
        uint32_t ended = 0;
        for (size_t i = 0; i < g_made.size(); ++i)
            if (g_made[i].alive && !g_made[i].holds && !g_made[i].scripts) End(i + 1), ++ended;
        return ended;
    }
    /// A frame: `end` is called for what ended since the last one.
    inline void Frame()
    {
        std::vector<WXL_Object> ending;
        ending.swap(g_ending);
        for (const WXL_Object object : ending)
        {
            Made&           made = g_made[size_t(object - 1)];
            const MadeType& type = g_types[made.type - 1];
            made.ended           = true;
            Trace("object %llu of %s ends", static_cast<unsigned long long>(object), type.name.c_str());
            if (!type.end || g_disabled) continue;
            if (const DWORD code = fake::FaultOf([end = type.end, self = made.self] { end(self); }))
            {
                g_disabled = true;
                Trace("%s faulted in the end of an object: 0x%08lX", type.name.c_str(), code);
            }
        }
    }

    inline WXL_ObjectType __cdecl ObjectType(const char* name, const WXL_ScriptMethod* methods, uint32_t count,
                                             WXL_ObjectEndFn end)
    {
        if (!name || !*name || std::strlen(name) > WXL_SCRIPT_MAX_NAME || (count && !methods)) return 0;
        for (const MadeType& type : g_types)
            if (type.name == name) return 0;
        MadeType type{ name, {}, end };
        for (uint32_t i = 0; i < count; ++i)
        {
            if (!methods[i].name || !*methods[i].name || !methods[i].fn) return 0;
            for (const Added& known : type.methods)
                if (known.name == methods[i].name) return 0;
            type.methods.push_back({ methods[i].name, methods[i].fn });
        }
        g_types.push_back(std::move(type));
        return WXL_ObjectType(g_types.size());
    }
    inline WXL_Object __cdecl ObjectNew(WXL_ObjectType type, void* self)
    {
        if (!type || type > g_types.size()) return 0;
        g_made.push_back(Made{ type, self, 1, 0, true, false });
        return g_made.size();
    }
    inline WXL_Object __cdecl ObjectOf(WXL_ScriptCall* call, int index, WXL_ObjectType type)
    {
        const Value* v    = At(call, index);
        const Made*  made = v && v->type == 7 ? FindMade(v->object) : nullptr;
        return made && made->alive && made->type == type ? v->object : 0;
    }
    inline void* __cdecl ObjectSelf(WXL_Object object, WXL_ObjectType type)
    {
        const Made* made = FindMade(object);
        return made && !made->ended && made->type == type ? made->self : nullptr;
    }
    inline int __cdecl ObjectAlive(WXL_Object object)
    {
        const Made* made = FindMade(object);
        return made && made->alive;
    }
    inline int __cdecl ObjectHold(WXL_Object object)
    {
        Made* made = FindMade(object);
        if (!made || !made->alive) return 0;
        ++made->holds;
        return 1;
    }
    inline void __cdecl ObjectRelease(WXL_Object object)
    {
        Made* made = FindMade(object);
        if (made && made->holds) --made->holds;
    }

    inline bool  ObjectIsAlive(uint64_t object) { return ObjectAlive(object) != 0; }
    inline Value ObjectValueOf(uint64_t object) { return ObjectValue(object); }

    /// As on a client that tells no frame under the mouse: it ends before MouseFocus.
    inline const WXL_ScriptApi g_api = {
        offsetof(WXL_ScriptApi, MouseFocus), WXL_SCRIPT_API_VERSION, &AddFunction, &Count, &Type,  &Number,
        &Bool,                 &Text,                  &WidgetOf,     &FunctionOf,  &Secure,       &StateOf,
        &Return,               &Fail,                  &WidgetAlive,  &WidgetType,  &WidgetIs,     &WidgetName,
        &WidgetParent,         &WidgetShown,           &WidgetVisible, &WidgetRect, &WidgetScale,  &WidgetAlpha,
        &FunctionAlive,        &FunctionCall,          &FunctionDrop,  &ObjectType, &ObjectNew,   &ObjectOf,
        &ObjectSelf,           &ObjectAlive,           &ObjectHold,    &ObjectRelease, &FunctionIs, &FunctionForward,
        &GlobalText,           &FunctionCallOwn,       nullptr,        nullptr,     nullptr,      nullptr,
        nullptr,               nullptr,                nullptr,       nullptr,
    };

    inline bool Has(const std::string& name)
    {
        // A method of a type, "type:method".
        for (const MadeType& type : g_types)
            for (const Added& method : type.methods)
                if (type.name + ":" + method.name == name) return true;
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
        // "type:method": a method of an object, whose argument 1 is checked before the extension is entered.
        const size_t colon = name.find(':');
        if (colon != std::string::npos)
        {
            for (size_t t = 0; t < g_types.size(); ++t)
            {
                if (g_types[t].name != name.substr(0, colon)) continue;
                for (const Added& method : g_types[t].methods)
                    if (method.name == name.substr(colon + 1)) fn = method.fn;
                const Made* made = !args.empty() && args[0].type == 7 ? FindMade(args[0].object) : nullptr;
                if (fn && !(made && made->alive && made->type == t + 1))
                {
                    const std::string usage = "Usage: " + name + "()";
                    Trace("%s raised: %s", name.c_str(), usage.c_str());
                    if (error) *error = usage;
                    return false;
                }
            }
        }
        if (fn && g_disabled)
        {
            if (error) *error = name + ": its extension is disabled";
            return false;
        }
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
        const DWORD code = fake::FaultOf([fn, &call] { fn(&call.head); });
        ui::g_running = running;
        g_endedAs     = g_taint;
        g_taint       = found;
        if (code)
        {
            g_disabled = true;
            Trace("%s faulted: 0x%08lX", shown.c_str(), code);
            if (error) *error = name + ": its extension faulted and is disabled";
            return false;
        }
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

    /// The interface is reloaded: every widget and every object ends, and no kept function can be called again.
    inline void Reload()
    {
        for (Object& object : g_objects) object.alive = false;
        ++g_interface;
        for (size_t i = 0; i < g_made.size(); ++i) End(i + 1);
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
        g_globals.clear();
        g_endedAs.clear();
        g_disabled = false;
        g_errors = 0;
    }
}
