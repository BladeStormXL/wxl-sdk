// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.hooks for the checks and the fake host: made-up functions of a client that can be hooked, called as the client would call them.

#pragma once

#include "FakeCore.hpp"

#include "wxl/abi/Hooks.h"

#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace fake::hooks
{
    /// Up to four arguments, whole numbers and pointers: what the caller and the hook pass in registers, whatever their types.
    using Any = uint64_t(__cdecl*)(uint64_t, uint64_t, uint64_t, uint64_t);

    struct On
    {
        uint32_t      number;
        uint32_t      self;
        int32_t       order;
        WXL_HookCode  mine;
        WXL_HookCode* next; // its place never moves, and is never freed
    };

    struct Function
    {
        std::string     name;
        bool            truth  = false; // it answers a bool: the lowest byte alone counts
        uint64_t        answer = 0;
        uint32_t        state  = WXL_HOOK_CAN;
        uint32_t        calls  = 0;     // those that reached the function itself
        uint64_t        signature = 0;  // 0: any
        uint64_t        layout    = 0;
        std::vector<On> on;
    };

    constexpr size_t             kMost = 8;
    inline std::vector<Function> g_functions; // the first kMost
    inline uint32_t              g_last = 0;
    inline uint32_t              g_detached = 0;

    template <size_t I>
    uint64_t __cdecl Itself(uint64_t, uint64_t, uint64_t, uint64_t)
    {
        ++g_functions[I].calls;
        return g_functions[I].answer;
    }
    template <size_t... I>
    Any Of(size_t which, std::index_sequence<I...>)
    {
        static constexpr Any all[] = { &Itself<I>... };
        return all[which];
    }

    inline Function* FunctionOf(const char* name)
    {
        for (Function& f : g_functions)
            if (name && f.name == name) return &f;
        return nullptr;
    }

    inline Any First(Function& f)
    {
        if (!f.on.empty()) return reinterpret_cast<Any>(f.on.front().mine);
        return Of(static_cast<size_t>(&f - g_functions.data()), std::make_index_sequence<kMost>());
    }

    /// Each goes on to the one after it, the last to the function.
    inline void Chain(Function& f)
    {
        auto next = reinterpret_cast<WXL_HookCode>(Of(static_cast<size_t>(&f - g_functions.data()), std::make_index_sequence<kMost>()));
        for (auto one = f.on.rbegin(); one != f.on.rend(); ++one)
        {
            *one->next = next;
            next       = one->mine;
        }
    }

    inline uint32_t __cdecl Find(const char* name, uint64_t signature)
    {
        const Function* f = FunctionOf(name);
        return !name ? WXL_HOOK_ARGUMENT : !f ? WXL_HOOK_NO_NAME : f->signature && f->signature != signature ? WXL_HOOK_CHANGED : f->state;
    }

    inline int __cdecl Describe(const char* name, uint32_t which, WXL_HookFunction* out)
    {
        Function* f = FunctionOf(name);
        if (!f || which || !out || out->structSize < sizeof *out) return 0;
        *out = { out->structSize, f->state, f->signature, f->layout, f->name.c_str(), "", "Fake.cpp", 1, 0, uint32_t(f->on.size()), 0,
                 f->state == WXL_HOOK_CAN ? reinterpret_cast<WXL_HookCode>(First(*f)) : nullptr };
        return 1;
    }

    inline uint32_t __cdecl Attach(const WXL_HookRequest* request, uint32_t* hook, WXL_HookCode** next)
    {
        uint32_t why = !request || request->structSize < sizeof *request || !request->mine || !hook || !next ? WXL_HOOK_ARGUMENT
                       : !g_lowLevel ? WXL_HOOK_DENIED : Find(request->name, request->signature);
        Function* f = why == WXL_HOOK_CAN ? FunctionOf(request->name) : nullptr;
        if (f && request->flags & WXL_HOOK_READS_FIELDS && f->layout != request->layout) why = WXL_HOOK_LAYOUT;
        if (why != WXL_HOOK_CAN)
        {
            g_log.push_back(std::string("hooks: refused on ") + (request && request->name ? request->name : "?") + ": " + std::to_string(why));
            return why;
        }
        auto at = f->on.begin();
        while (at != f->on.end() && at->order < request->order) ++at;
        auto* const way = new WXL_HookCode(nullptr); // left to the process exit
        *next = way, *hook = ++g_last;
        f->on.insert(at, On{ g_last, request->self, request->order, request->mine, way });
        Chain(*f);
        g_log.push_back("hooks: on " + f->name);
        return WXL_HOOK_CAN;
    }

    inline int __cdecl Detach(uint32_t self, uint32_t hook)
    {
        for (Function& f : g_functions)
            for (auto one = f.on.begin(); one != f.on.end(); ++one)
            {
                if (one->number != hook || one->self != self) continue;
                f.on.erase(one);
                Chain(f);
                ++g_detached;
                g_log.push_back("hooks: off " + f.name);
                return 1;
            }
        return 0;
    }

    inline const WXL_HooksApi g_api = { sizeof(WXL_HooksApi), WXL_HOOKS_API_VERSION, &Find, &Describe, &Attach, &Detach };

    inline void Publish()
    {
        g_functions.reserve(kMost); // a function is found again by its place
        fake::Publish(WXL_HOOKS_API_NAME, WXL_HOOKS_API_VERSION, const_cast<WXL_HooksApi*>(&g_api));
    }

    /// "Name", "Name=<number>", "Name=true" or "Name=false": one more function, and what it answers. False: not in that form, or too many.
    inline bool Add(const std::string& text)
    {
        const size_t equal = text.find('=');
        Function     f;
        f.name = text.substr(0, equal);
        if (f.name.empty() || g_functions.size() == kMost) return false;
        if (equal != std::string::npos)
        {
            const std::string answer = text.substr(equal + 1);
            f.truth  = answer == "true" || answer == "false";
            f.answer = f.truth ? answer == "true" : std::strtoull(answer.c_str(), nullptr, 0);
        }
        g_functions.push_back(std::move(f));
        return true;
    }

    /// Calls a function as the client does, its hooks met: "Name 3 word" passes a number and a text. The log has the answer.
    inline bool Call(const std::string& text)
    {
        std::vector<std::string> words;
        for (size_t at = 0; at < text.size();)
        {
            const size_t end = std::min(text.find(' ', at), text.size());
            if (end > at) words.push_back(text.substr(at, end - at));
            at = end + 1;
        }
        Function* f = words.empty() ? nullptr : FunctionOf(words[0].c_str());
        if (!f || words.size() > 5) return false;
        uint64_t    given[4] = {};
        std::string line     = "hooks: " + f->name + "(";
        for (size_t i = 1; i < words.size(); ++i)
        {
            char*          end    = nullptr;
            const uint64_t number = std::strtoull(words[i].c_str(), &end, 0);
            given[i - 1]          = *end ? reinterpret_cast<uint64_t>(words[i].c_str()) : number;
            line += (i > 1 ? ", " : "") + words[i];
        }
        const uint64_t said = First(*f)(given[0], given[1], given[2], given[3]);
        g_log.push_back(line + ") = " + (f->truth ? (said & 0xFF ? "true" : "false") : std::to_string(static_cast<int32_t>(said))));
        return true;
    }
}
