// SPDX-License-Identifier: GPL-3.0-or-later
// The interface from an extension: a global function, an event of its own and a script that makes a frame listen.

#include <wxl/wxl.hpp>

using namespace wxl;

namespace
{
    constexpr float kPeriod = 5.0f; // seconds between two events

    Service<WXL_LuaApi> lua;
    Service<Interface>  ui;
    uint32_t            raised = 0;

    // WxlLua_Raised(): how many times the event was raised. A push may leave the function without returning, so
    // nothing here has a destructor (wxl/abi/Lua.h).
    int __cdecl Raised(void* state)
    {
        lua->PushNumber(state, raised);
        return 1;
    }

    // Run after each load of the login screens and of the game interface: a frame hears the event and shows it, in
    // the chat frame in game, in a line at the top of the login screens, which have none.
    constexpr char kListen[] = R"lua(
local frame = CreateFrame("Frame", nil, GlueParent)
local line
if GlueParent then
    frame:SetAllPoints(GlueParent)
    frame:SetFrameStrata("TOOLTIP")
    line = frame:CreateFontString(nil, "OVERLAY", "GlueFontNormal")
    line:SetPoint("TOP", 0, -16)
end
frame:RegisterEvent("WXL_LUA_TICK")
frame:SetScript("OnEvent", function(self, event, count, text)
    local heard = "wxl-lua: " .. event .. " " .. count .. " " .. text .. ", raised " .. WxlLua_Raised() .. " time(s)"
    if line then line:SetText(heard) else DEFAULT_CHAT_FRAME:AddMessage(heard) end
end)
)lua";
}

class LuaExample : public Extension
{
    InterfaceEvent tick;
    float          waited = 0;

    void OnStart() override
    {
        if (!lua || !ui)
        {
            Log::Warn("this core has no wxl.lua or no wxl.interface");
            return;
        }
        lua->RegisterFunction("WxlLua_Raised", &Raised);
        tick = ui->AddEvent("WXL_LUA_TICK", Interface::Glue | Interface::Game);
        if (auto added = ui->AddScript("wxl-lua", kListen, Interface::Glue | Interface::Game, Interface::AfterLoad); !added)
            Log::Warn("no script: {}", added.Message());
    }

    void OnUpdate(float dt, uint32_t) override
    {
        waited += dt;
        if (waited < kPeriod || !tick.Ready()) return; // no interface in place yet, or one without the event
        waited = 0;
        ++raised;
        if (auto heard = tick.Raise(raised, "tick")) Log::Info("raised WXL_LUA_TICK {}", raised);
        else Log::Warn("WXL_LUA_TICK {} not raised: {}", raised, heard.Message());
    }
};

Export<LuaExample> extension;
