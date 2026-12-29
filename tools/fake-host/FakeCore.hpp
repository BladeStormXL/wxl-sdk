// SPDX-License-Identifier: GPL-3.0-or-later
// A fake core for the checks and the fake host: the WXL_Api table, its bus and its services.

#pragma once

#include "wxl/Common.hpp"
#include "wxl/Events.hpp"
#include "wxl/abi/Plugin.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace fake
{
    struct Entry
    {
        uint32_t      event;
        WXL_Handle    subject;
        int32_t       priority;
        WXL_EventFn   fn;
        void*         user;
        WXL_ReleaseFn release;
        uint32_t      generation;
        bool          ended;
    };

    struct Service
    {
        std::string name;
        uint32_t    version;
        void*       iface;
    };

    inline std::vector<Entry*>      g_entries; // index = connection index
    inline std::vector<std::string> g_log;
    inline std::vector<Service>     g_services;
    inline std::vector<std::string> g_hooks;    // always empty: the table has none
    inline std::vector<std::string> g_refused;  // always empty: nothing here asks for a permission
    inline std::vector<std::string> g_lookups;  // "name vN" per GetInterface
    inline const char*              g_language = "";     // what WXL_Api::Language answers; empty: a client that does not tell
    inline bool                     g_lowLevel = true;   // permissions.low_level: wxl.hooks asks it
    inline int                      g_walking  = 0;
    inline uint32_t                 g_releases = 0;

    inline void __cdecl Log(int, const char* tag, const char* fmt, ...)
    {
        char line[2048];
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(line, sizeof line, fmt, args);
        va_end(args);
        g_log.push_back(std::string(tag ? tag : "?") + ": " + line);
    }

    inline bool Logged(const std::string& line)
    {
        return std::find(g_log.begin(), g_log.end(), line) != g_log.end();
    }

    inline void Settle()
    {
        if (g_walking) return;
        for (Entry* e : g_entries)
            if (e && e->ended && e->release)
            {
                WXL_ReleaseFn release = std::exchange(e->release, nullptr);
                ++g_releases;
                release(e->user);
            }
    }

    inline int __cdecl Connect(uint32_t event, WXL_Handle subject, int32_t priority, WXL_EventFn fn, void* user,
                               WXL_ReleaseFn release, WXL_Connection* out)
    {
        static uint32_t generation = 1;
        g_entries.push_back(new Entry{ event, subject, priority, fn, user, release, generation, false });
        *out = WXL_Connection{ uint32_t(g_entries.size() - 1), generation };
        generation += 2;
        return WXL_OK;
    }

    inline Entry* Find(WXL_Connection c)
    {
        if (c.index >= g_entries.size()) return nullptr;
        Entry* e = g_entries[c.index];
        return e && e->generation == c.generation && !e->ended ? e : nullptr;
    }

    inline int __cdecl Disconnect(WXL_Connection c)
    {
        Entry* e = Find(c);
        if (!e) return WXL_E_EXPIRED;
        e->ended = true;
        Settle();
        return WXL_OK;
    }

    inline int __cdecl Connected(WXL_Connection c) { return Find(c) ? WXL_OK : WXL_E_EXPIRED; }

    /// Raises an event about `subject` (empty: to the connections without one).
    inline void EmitFor(uint32_t event, WXL_Handle subject, const void* args)
    {
        std::vector<Entry*> order;
        for (Entry* e : g_entries)
            if (e && e->event == event) order.push_back(e);
        std::stable_sort(order.begin(), order.end(), [](const Entry* a, const Entry* b) { return a->priority < b->priority; });
        ++g_walking;
        for (Entry* e : order)
        {
            if (e->ended) continue;
            if (e->subject.generation && (e->subject.index != subject.index || e->subject.generation != subject.generation))
                continue;
            e->fn(e->user, args);
        }
        --g_walking;
        Settle();
    }

    inline void __cdecl Emit(uint32_t event, const void* args) { EmitFor(event, WXL_Handle{}, args); }

    template <wxl::events::Event E>
    void Raise(const wxl::events::Args<E>& args)
    {
        Emit(uint32_t(E), &args);
    }

    /// Ends the connections about an object, as the core does when it expires.
    inline void Expire(WXL_Handle subject)
    {
        for (Entry* e : g_entries)
            if (e && !e->ended && e->subject.index == subject.index && e->subject.generation == subject.generation)
                e->ended = true;
        Settle();
    }

    inline uint32_t Live(uint32_t event)
    {
        uint32_t n = 0;
        for (Entry* e : g_entries)
            if (e && !e->ended && e->event == event) ++n;
        return n;
    }

    inline uint32_t __cdecl Self() { return 1; }

    /// Runs fn(context) under a guard, as the core runs an extension's code: 0 when it returned, else the code of the
    /// fault that left it. No object with a destructor lives here.
    inline DWORD Faulted(void (*fn)(void*), void* context)
    {
        WXL_SEH_TRY(wxl::seh::Catch::Any)
        {
            wxl::seh::Called(fn, context);
            return 0;
        }
        WXL_SEH_EXCEPT
        {
            return WXL_SEH_FAULT().code;
        }
    }

    /// Faulted, for a lambda with captures.
    template <class F>
    DWORD FaultOf(F f)
    {
        return Faulted([](void* p) { (*static_cast<F*>(p))(); }, &f);
    }

    inline int __cdecl Run(uint32_t, void(__cdecl* fn)(void*), void* context)
    {
        if (!fn) return WXL_E_INVALID_ARGUMENT;
        fn(context);
        return WXL_OK;
    }

    inline void __cdecl Publish(const char* name, uint32_t version, void* iface)
    {
        g_services.push_back({ name, version, iface });
    }

    inline void* __cdecl GetInterface(const char* name, uint32_t version)
    {
        g_lookups.push_back(std::string(name ? name : "?") + " v" + std::to_string(version));
        if (!name) return nullptr;
        const Service* best = nullptr;
        for (const Service& s : g_services)
            if (s.name == name && s.version >= version && (!best || s.version > best->version)) best = &s;
        return best ? best->iface : nullptr;
    }

    inline WXL_Api MakeApi()
    {
        WXL_Api api{};
        api.structSize       = sizeof api;
        api.apiVersion       = WXL_API_VERSION;
        api.Log              = &Log;
        api.Connect          = &Connect;
        api.Disconnect       = &Disconnect;
        api.Connected        = &Connected;
        api.Emit             = &Emit;
        api.Self             = &Self;
        api.Run              = &Run;
        api.PublishInterface = &Publish;
        api.GetInterface     = &GetInterface;
        api.Language         = []() -> const char* { return g_language; };
        return api;
    }
}
