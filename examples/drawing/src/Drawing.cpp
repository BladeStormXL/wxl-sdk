// SPDX-License-Identifier: GPL-3.0-or-later
// Three script functions over wxl.drawing, the same source for the 32-bit and the 64-bit client: a frame that cuts what it
// holds, a level of its own, an order inside a layer. Each answers the script "done", "blocked" or "refused". On a client that
// draws nothing more they are there all the same, and refuse.

#include <wxl/Drawing.hpp>
#include <wxl/wxl.hpp>

#include <string>

using namespace wxl;

namespace
{
    Service<Interface> ui;
    Service<Drawing>   drawing;

    const char* Said(Drawn answer) { return answer == Drawn::Done ? "done" : answer == Drawn::Blocked ? "blocked" : "refused"; }

    // Run after each load of an interface: a frame of 100 by 40 that shows the middle of a larger one, over two textures whose
    // order is given.
    constexpr char kPicture[] = R"lua(
local frame = CreateFrame("Frame", "WxlDrawingFrame", GlueParent or UIParent)
frame:SetWidth(100)
frame:SetHeight(40)
frame:SetPoint("CENTER")
local inside = CreateFrame("Frame", nil, frame)
inside:SetWidth(200)
inside:SetHeight(80)
inside:SetPoint("CENTER")
local under, over = inside:CreateTexture(nil, "ARTWORK"), inside:CreateTexture(nil, "ARTWORK")
under:SetTexture(0.8, 0.1, 0.1)
under:SetAllPoints()
over:SetTexture(0.1, 0.1, 0.8)
over:SetWidth(20)
over:SetHeight(80)
over:SetPoint("CENTER")
WxlDrawing_Clip(frame)
WxlDrawing_Level(frame, 500)
WxlDrawing_Order(under, 1)
WxlDrawing_Order(over, 2)
)lua";
}

class DrawingExample : public Extension
{
    void OnStart() override
    {
        // Asked by name: a later client can do more, and another may do less.
        if (!drawing) Log::Info("no wxl.drawing service, nothing more is drawn");
        else
            for (const char* what : { WXL_DRAWING_CLIPPING, WXL_DRAWING_LEVELS, WXL_DRAWING_SUB_LEVELS })
                Log::Info("{}: {}", what, drawing->Can(what) ? "yes" : "no");
        if (!ui) return;

        const auto add = [](const char* name, auto f) {
            if (auto taken = ui->AddFunction(name, f); !taken) Log::Warn("{} is not added: {}", name, taken.Message());
        };
        // WxlDrawing_Clip(frame): what the frame holds is cut to it, and the part cut away takes no mouse. "blocked": the script is
        // an addon's, in combat, on a protected frame. The script may ask again after the combat; nothing here does it for it.
        add("WxlDrawing_Clip", [](ScriptCall& call) {
            const Widget frame = call.Widget(1);
            if (!frame) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->Clip(frame, Drawing::Children | Drawing::Own | Drawing::Mouse) : Drawn::Refused));
        });
        // WxlDrawing_Level(frame, level): a level that no longer follows the parent.
        add("WxlDrawing_Level", [](ScriptCall& call) {
            const Widget frame = call.Widget(1);
            if (!frame) return call.Fail("a widget is expected");
            const auto level = static_cast<int32_t>(call.Number(2));
            return call.Return(Said(drawing ? drawing->Level(frame, level, Drawing::LevelFixed) : Drawn::Refused));
        });
        // WxlDrawing_Order(region, sub-level): the place of a texture or a text inside its layer.
        add("WxlDrawing_Order", [](ScriptCall& call) {
            const Widget region = call.Widget(1);
            if (!region) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->SubLevel(region, static_cast<int32_t>(call.Number(2))) : Drawn::Refused));
        });
        if (drawing)
            if (auto run = ui->AddScript("wxl-drawing", kPicture, Interface::Glue | Interface::Game, Interface::AfterLoad); !run)
                Log::Warn("no picture: {}", run.Message());
    }
};

Export<DrawingExample> extension;
