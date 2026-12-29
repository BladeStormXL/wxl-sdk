// SPDX-License-Identifier: GPL-3.0-or-later
// A hook by name: the scripts are told that an addon is loaded which is not there, and the client answers for all the others.

#include "AddOns.hpp"

#include <wxl/Hook.hpp>
#include <wxl/wxl.hpp>

#include <cstring>

using namespace wxl;

namespace
{
    Hook<hooks::IsAddOnLoaded> loaded;
}

class HookExample : public Extension
{
    void OnStart() override
    {
        const HookAnswer on = loaded.Attach([](const char* name) -> bool {
            // Before: here. Instead: this answer. After: what Next answered may be changed.
            return (name && !std::strcmp(name, "WxlHookGhost")) || loaded.Next(name);
        });
        if (on) Log::Info("hooked");
        else Log::Warn("the game goes on without the ghost: {}", on.Message()); // the reason is in the log already, as an error
    }

    // The hook is off by now: the core took it away. A Hook takes itself away when it is destroyed too, or with Detach().
    void OnStop() override { Log::Info("stopped"); }
};

Export<HookExample> extension;
