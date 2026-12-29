// SPDX-License-Identifier: GPL-3.0-or-later
// Greets the player after entering the world, as its settings say, and tells what it holds when one changes.

#include "GreeterSettings.settings.hpp"

#include <wxl/wxl.hpp>

using namespace wxl;

class Greeter : public Extension
{
    Settings<GreeterSettings> settings;
    float                     waited  = 0;
    bool                      waiting = false;
    int                       greeted = 0;

    void OnStart() override
    {
        settings.Start();
    }

    void OnWorldEnter(MapId) override
    {
        waiting = settings->Enabled && greeted < settings->Times;
        waited  = 0;
    }

    void OnWorldLeave(MapId) override
    {
        waiting = false;
    }

    void OnUpdate(float dt, uint32_t) override
    {
        if (!waiting || (waited += dt) < settings->Delay) return;
        waiting = false;
        ++greeted;
        Log::Info("{}", settings->Text);
    }

    void OnSettingChanged(const SettingChangedArgs& change) override
    {
        Log::Info("{} is now {}", change.key, change.value);
    }
};

Export<Greeter> extension;
