// SPDX-License-Identifier: GPL-3.0-or-later
// Script functions over wxl.drawing, the same source for the 32-bit and the 64-bit client: a frame that cuts what it holds, a
// level of its own, an order inside a layer, borders that do not stretch, a texture that is turned, a round icon, a sweep in
// place of the shade of a cooldown, an animation of another piece than the one its group is on, a text of so many lines, a
// window drawn as one piece, a texture with a scale or with its corners moved. Each answers the script "done", "blocked" or
// "refused". On a client that draws nothing more they are there all the same, and refuse.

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
    // order is given; under it a button of the client's own art, made wider with its ends as they are, and an arrow on its side.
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
local free = CreateFrame("Frame", nil, GlueParent or UIParent)
free:SetWidth(200)
free:SetHeight(40)
free:SetPoint("TOP", frame, "BOTTOM", 0, -10)
local button, arrow = free:CreateTexture(nil, "ARTWORK"), free:CreateTexture(nil, "ARTWORK")
button:SetTexture("Interface\\Buttons\\UI-Panel-Button-Up")
button:SetAllPoints()
arrow:SetTexture("Interface\\Buttons\\UI-ScrollBar-ScrollDownButton-Up")
arrow:SetTexCoord(0.25, 0.75, 0.25, 0.75)
arrow:SetWidth(32)
arrow:SetHeight(32)
arrow:SetPoint("TOP", button, "BOTTOM", 0, -10)
WxlDrawing_Slices(button, 0, 0.625, 0, 0.6875, 8)
WxlDrawing_Turn(arrow, 0.25)
-- The first frame as one piece: nothing of another frame can come between its parts. What changes all the time is not in it. The
-- arrow smaller, with its anchor. A line above that frame that ends with "..." where it would go on.
WxlDrawing_Flat(frame, true)
WxlDrawing_Scale(arrow, 0.75)
local line = free:CreateFontString(nil, "ARTWORK")
line:SetFont("Fonts\\FRIZQT__.TTF", 12)
line:SetWidth(200)
line:SetPoint("BOTTOM", frame, "TOP", 0, 6)
line:SetText("One line of a text that is longer than the place it has")
WxlDrawing_Lines(line, 1, 1)
-- One group of one frame, three animations of other pieces: the arrow turns, the button moves a little, then is half as strong and
-- stays so. "Animation" is the class that does nothing by itself: refused, or once the extension has ended, nothing is seen.
if WxlDrawing_Can("animations") then
    local group = frame:CreateAnimationGroup()
    local function piece(order, seconds)
        local animation = group:CreateAnimation("Animation")
        animation:SetOrder(order)
        animation:SetDuration(seconds)
        return animation
    end
    WxlDrawing_Animate(piece(1, 2), arrow, "turn", 0.25, 1.25)
    WxlDrawing_Animate(piece(1, 2), button, "move", 20, 0)
    WxlDrawing_Animate(piece(2, 1), button, "alpha", 1, 0.5)
    WxlDrawing_KeepAlpha(group, true)
    group:Play()
end
-- Asked here, when the window is made: at the start of the client the answer can still be no. Without them the icon stays square
-- and the cooldown the stock one. The mask has an alpha of 0: it masks all the same, and never shows as a texture of its own.
local icon = free:CreateTexture(nil, "ARTWORK")
icon:SetTexture("Interface\\Icons\\INV_Misc_Book_09")
icon:SetWidth(64)
icon:SetHeight(64)
icon:SetPoint("TOP", arrow, "BOTTOM", 0, -10)
local mask
if WxlDrawing_Can("masks") then
    mask = free:CreateTexture(nil, "ARTWORK")
    mask:SetTexture("Interface\\CharacterFrame\\TempPortraitAlphaMask")
    mask:SetAllPoints(icon)
    mask:SetAlpha(0)
    WxlDrawing_Mask(icon, mask)
end
if not UIParent then return end -- the login screens have no cooldown
local cooldown = CreateFrame("Cooldown", nil, free)
cooldown:SetAllPoints(icon)
local start, length = GetTime(), 60
cooldown:SetCooldown(start, length)
if WxlDrawing_Can("effects") then
    WxlDrawing_OwnDrawing(cooldown, false)
    local shade = cooldown:CreateTexture(nil, "ARTWORK")
    shade:SetTexture(0, 0, 0, 0.7)
    shade:SetAllPoints()
    if mask then WxlDrawing_Mask(shade, mask) end -- one mask for both
    cooldown:SetScript("OnUpdate", function(self)
        -- An error: the extension has ended, by a fault or otherwise. The shade would show whole from now on, over the one the cooldown
        -- draws itself again.
        if pcall(WxlDrawing_Sweep, shade, math.min((GetTime() - start) / length, 1), 1) then return end
        shade:Hide()
        self:SetScript("OnUpdate", nil)
    end)
end
)lua";
}

class DrawingExample : public Extension
{
    void OnStart() override
    {
        // Asked by name: a later client can do more, and another may do less.
        if (!drawing) Log::Info("no wxl.drawing service, nothing more is drawn");
        else
            for (const char* what : { WXL_DRAWING_CLIPPING, WXL_DRAWING_LEVELS, WXL_DRAWING_SUB_LEVELS, WXL_DRAWING_PICTURES,
                                      WXL_DRAWING_TURNS, WXL_DRAWING_OWN_DRAWING, WXL_DRAWING_ANIMATIONS, WXL_DRAWING_TEXT,
                                      WXL_DRAWING_LOOKS, WXL_DRAWING_SCALE, WXL_DRAWING_CORNERS })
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
        // WxlDrawing_Slices(texture, left, right, top, bottom, border): a part of its file, with borders of so many pixels that keep
        // their size; what is between them is repeated. The file comes first: the borders are measured against it.
        add("WxlDrawing_Slices", [](ScriptCall& call) {
            const Widget texture = call.Widget(1);
            if (!texture) return call.Fail("a widget is expected");
            const auto     at = [&](int argument) { return static_cast<float>(call.Number(argument)); };
            DrawingPicture picture;
            picture.Part(at(2), at(3), at(4), at(5)).Margins(at(6)).Repeats(Drawing::RepeatX);
            return call.Return(Said(drawing ? drawing->Picture(texture, picture) : Drawn::Refused));
        });
        // WxlDrawing_Turn(texture, turns): around its middle, clockwise.
        add("WxlDrawing_Turn", [](ScriptCall& call) {
            const Widget texture = call.Widget(1);
            if (!texture) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->Turn(texture, static_cast<float>(call.Number(2))) : Drawn::Refused));
        });
        // WxlDrawing_Can(what): whether the client can do it now, "masks" and "effects" among others.
        add("WxlDrawing_Can", [](ScriptCall& call) { return call.Return(drawing && drawing->Can(std::string(call.Text(1)).c_str())); });
        // WxlDrawing_Mask(texture, mask): the texture shows where the other one does.
        add("WxlDrawing_Mask", [](ScriptCall& call) {
            const Widget texture = call.Widget(1), mask = call.Widget(2);
            if (!texture || !mask) return call.Fail("two widgets are expected");
            return call.Return(Said(drawing ? drawing->Masks(texture, { mask }) : Drawn::Refused));
        });
        // WxlDrawing_Sweep(texture, from, to): the part of it from one angle to the other, in turns, clockwise from the top.
        add("WxlDrawing_Sweep", [](ScriptCall& call) {
            const Widget texture = call.Widget(1);
            if (!texture) return call.Fail("a widget is expected");
            const auto from = static_cast<float>(call.Number(2)), to = static_cast<float>(call.Number(3));
            return call.Return(Said(drawing ? drawing->Effect(texture, DrawingEffect().Sweep(from, to)) : Drawn::Refused));
        });
        // WxlDrawing_OwnDrawing(frame, on): whether a cooldown or a status bar draws its shade or its bar.
        add("WxlDrawing_OwnDrawing", [](ScriptCall& call) {
            const Widget frame = call.Widget(1);
            if (!frame) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->OwnDrawing(frame, call.Bool(2)) : Drawn::Refused));
        });
        // WxlDrawing_Animate(animation, target, "alpha" or "move" or "turn", from, to): what the animation does from now on, on a target
        // of any parent; without "from" and "to" the animation does what its class does again.
        add("WxlDrawing_Animate", [](ScriptCall& call) {
            const Widget animation = call.Widget(1), target = call.Widget(2);
            if (!animation) return call.Fail("a widget is expected");
            if (!drawing) return call.Return(Said(Drawn::Refused));
            if (call.Count() < 5) return call.Return(Said(drawing->NoAnimation(animation)));
            const std::string what(call.Text(3));
            const uint32_t    property = what == "alpha" ? WXL_ANIMATE_ALPHA : what == "move" ? WXL_ANIMATE_MOVE : WXL_ANIMATE_TURN;
            const auto        from = static_cast<float>(call.Number(4)), to = static_cast<float>(call.Number(5));
            return call.Return(Said(drawing->Animation(animation, DrawingAnimation(property, target).From(from).To(to))));
        });
        // WxlDrawing_KeepAlpha(group, on): whether what its alpha animations changed keeps the last alpha when the group ends.
        add("WxlDrawing_KeepAlpha", [](ScriptCall& call) {
            const Widget group = call.Widget(1);
            if (!group) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->KeepAlpha(group, call.Bool(2)) : Drawn::Refused));
        });
        // WxlDrawing_Lines(text, lines, scale): the lines it has at most, 0 for no limit, and how many times as high its letters are.
        add("WxlDrawing_Lines", [](ScriptCall& call) {
            const Widget string = call.Widget(1);
            if (!string) return call.Fail("a widget is expected");
            const auto text = DrawingText().Lines(static_cast<uint32_t>(call.Number(2))).Scale(static_cast<float>(call.Number(3)));
            return call.Return(Said(drawing ? drawing->Text(string, text) : Drawn::Refused));
        });
        // WxlDrawing_Flat(frame, on): whether it is drawn as one piece with the frames below it. "blocked" as WxlDrawing_Clip.
        add("WxlDrawing_Flat", [](ScriptCall& call) {
            const Widget frame = call.Widget(1);
            if (!frame) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->Look(frame, call.Bool(2) ? Drawing::Flat : 0) : Drawn::Refused));
        });
        // WxlDrawing_Scale(region, scale): of a texture or a text, times that of its frame. "blocked" as WxlDrawing_Clip.
        add("WxlDrawing_Scale", [](ScriptCall& call) {
            const Widget region = call.Widget(1);
            if (!region) return call.Fail("a widget is expected");
            return call.Return(Said(drawing ? drawing->Scale(region, static_cast<float>(call.Number(2))) : Drawn::Refused));
        });
        // WxlDrawing_Corners(texture, x, y, ...): how far its corners are from their places, y up, in the order upper left, lower left,
        // upper right, lower right; what is left out is at rest, all of it without numbers.
        add("WxlDrawing_Corners", [](ScriptCall& call) {
            const Widget texture = call.Widget(1);
            if (!texture) return call.Fail("a widget is expected");
            DrawingCorners corners;
            for (uint32_t i = WXL_CORNER_UPPER_LEFT; i <= WXL_CORNER_LOWER_RIGHT; ++i)
            {
                const int at = 2 + static_cast<int>(i) * 2;
                corners.Move(i, static_cast<float>(call.Number(at)), static_cast<float>(call.Number(at + 1)));
            }
            return call.Return(Said(drawing ? drawing->Corners(texture, corners) : Drawn::Refused));
        });
        if (drawing)
            if (auto run = ui->AddScript("wxl-drawing", kPicture, Interface::Glue | Interface::Game, Interface::AfterLoad); !run)
                Log::Warn("no picture: {}", run.Message());
    }
};

Export<DrawingExample> extension;
