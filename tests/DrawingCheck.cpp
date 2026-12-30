// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-drawing-check.exe: wxl::Drawing over a table that notes what it was asked and answers what the check says.

#include "FakeCore.hpp"

#include "wxl/Drawing.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    struct Asked
    {
        char       what   = 0;
        WXL_Widget widget = 0;
        int32_t    number = 0;
        uint32_t   flags  = 0;
        bool operator==(const Asked&) const = default;
    };
    Asked g_asked;
    WXL_DrawingPicture g_picture;     ///< the last one asked for
    bool               g_pictured = false;
    float              g_turn[3] = {};
    int   g_answer = WXL_DRAWING_DONE;

    int __cdecl Can(const char* what) { return !std::strcmp(what, WXL_DRAWING_CLIPPING) ? 4 : 0; }
    int __cdecl Clip(WXL_Widget frame, uint32_t flags) { return g_asked = Asked{ 'c', frame, 0, flags }, g_answer; }
    int __cdecl Level(WXL_Widget frame, int32_t level, uint32_t flags) { return g_asked = Asked{ 'l', frame, level, flags }, g_answer; }
    int __cdecl SubLevel(WXL_Widget region, int32_t subLevel) { return g_asked = Asked{ 's', region, subLevel, 0 }, g_answer; }
    int __cdecl Picture(WXL_Widget texture, const WXL_DrawingPicture* picture)
    {
        g_asked = Asked{ 'p', texture, 0, 0 };
        if ((g_pictured = picture != nullptr)) g_picture = *picture;
        return g_answer;
    }
    int __cdecl Turn(WXL_Widget texture, float turns, float originX, float originY)
    {
        g_asked = Asked{ 't', texture, 0, 0 };
        g_turn[0] = turns, g_turn[1] = originX, g_turn[2] = originY;
        return g_answer;
    }

    WXL_DrawingMask    g_masks[3];
    const WXL_DrawingMask* g_maskArray = nullptr;
    WXL_DrawingEffect  g_effect;
    bool               g_effected = false;
    int __cdecl Masks(WXL_Widget texture, const WXL_DrawingMask* masks, uint32_t count)
    {
        g_asked = Asked{ 'm', texture, int32_t(count), 0 }, g_maskArray = masks;
        for (uint32_t i = 0; i < count && i < 3; ++i) g_masks[i] = masks[i];
        return g_answer;
    }
    int __cdecl Effect(WXL_Widget texture, const WXL_DrawingEffect* effect)
    {
        g_asked = Asked{ 'e', texture, 0, 0 };
        if ((g_effected = effect != nullptr)) g_effect = *effect;
        return g_answer;
    }
    int __cdecl OwnDrawing(WXL_Widget frame, int on) { return g_asked = Asked{ 'o', frame, on, 0 }, g_answer; }

    WXL_DrawingAnimation g_change;
    bool                 g_changed = false;
    int __cdecl Animation(WXL_Widget animation, const WXL_DrawingAnimation* change)
    {
        g_asked = Asked{ 'a', animation, 0, 0 };
        if ((g_changed = change != nullptr)) g_change = *change;
        return g_answer;
    }
    int __cdecl GroupEnd(WXL_Widget group, uint32_t flags) { return g_asked = Asked{ 'g', group, 0, flags }, g_answer; }

    WXL_DrawingText g_text;
    bool            g_texted = false;
    float           g_scale  = 0;
    int __cdecl Text(WXL_Widget string, const WXL_DrawingText* text)
    {
        g_asked = Asked{ 'x', string, 0, 0 };
        if ((g_texted = text != nullptr)) g_text = *text;
        return g_answer;
    }
    int __cdecl Look(WXL_Widget widget, uint32_t flags) { return g_asked = Asked{ 'k', widget, 0, flags }, g_answer; }
    int __cdecl Scale(WXL_Widget region, float scale) { return g_asked = Asked{ 'z', region, 0, 0 }, g_scale = scale, g_answer; }
    float g_seconds = 0;
    int __cdecl PlayFrom(WXL_Widget group, float seconds) { return g_asked = Asked{ 'f', group, 0, 0 }, g_seconds = seconds, g_answer; }

    float g_corners[8] = {};
    bool  g_cornered   = false;
    int __cdecl Corners(WXL_Widget texture, const float* offsets)
    {
        g_asked = Asked{ 'q', texture, 0, 0 };
        if ((g_cornered = offsets != nullptr)) std::copy_n(offsets, 8, g_corners);
        return g_answer;
    }

    WXL_DrawingApi g_drawing = { sizeof(WXL_DrawingApi), WXL_DRAWING_API_VERSION, &Can, &Clip, &Level, &SubLevel, &Picture, &Turn,
                                 &Masks, &Effect, &OwnDrawing, &Animation, &GroupEnd, &Text, &Look, &Scale, &PlayFrom,
                                 &Corners };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));
    const Widget frame(nullptr, 0x100000007ull); // a handle takes 64 bits

    // Absent, as on a client without it: nothing can be done, and nothing is asked.
    Service<Drawing> drawing;
    CHECK(!drawing);
    const Drawing none;
    CHECK(!none && !none.Table() && !none.Can(WXL_DRAWING_CLIPPING));
    CHECK(none.Clip(frame, Drawing::Children) == Drawn::Refused && none.Level(frame, 3) == Drawn::Refused && none.SubLevel(frame, 1) == Drawn::Refused);
    CHECK(none.Picture(frame, {}) == Drawn::Refused && none.NoPicture(frame) == Drawn::Refused && none.Turn(frame, 0.25f) == Drawn::Refused);
    CHECK(none.Masks(frame, { frame }) == Drawn::Refused && none.NoMasks(frame) == Drawn::Refused && none.Effect(frame, {}) == Drawn::Refused);
    CHECK(none.NoEffect(frame) == Drawn::Refused && none.OwnDrawing(frame, false) == Drawn::Refused);
    CHECK(none.Animation(frame, DrawingAnimation(WXL_ANIMATE_ALPHA)) == Drawn::Refused && none.NoAnimation(frame) == Drawn::Refused && none.KeepAlpha(frame) == Drawn::Refused);
    CHECK(none.GroupEnd(frame, Drawing::LastFrames) == Drawn::Refused);
    CHECK(none.Text(frame, {}) == Drawn::Refused && none.NoText(frame) == Drawn::Refused && none.Look(frame, 0) == Drawn::Refused && none.Scale(frame, 1) == Drawn::Refused);
    CHECK(none.PlayFrom(frame, 1) == Drawn::Refused && none.Corners(frame, {}) == Drawn::Refused &&
          none.NoCorners(frame) == Drawn::Refused);
    CHECK(g_asked == Asked{});

    api.PublishInterface(WXL_DRAWING_API_NAME, WXL_DRAWING_API_VERSION, &g_drawing);
    CHECK(drawing && drawing->Table() == &g_drawing);
    if (!drawing) return 1;
    CHECK(drawing->Can(WXL_DRAWING_CLIPPING) && !drawing->Can(WXL_DRAWING_SUB_LEVELS) && !drawing->Can("newer"));

    // Each goes to its own function with its values, and the three answers stay apart.
    struct Case
    {
        int   answer;
        Drawn drawn;
    };
    for (const Case one : { Case{ 1, Drawn::Done }, Case{ 0, Drawn::Refused }, Case{ -1, Drawn::Blocked } })
    {
        g_answer = one.answer;
        CHECK(drawing->Clip(frame, Drawing::Children | Drawing::Own | Drawing::Mouse) == one.drawn && g_asked == (Asked{ 'c', frame.Id(), 0, 7 }));
        CHECK(drawing->Level(frame, 9000, Drawing::LevelFixed | Drawing::StrataFixed) == one.drawn && g_asked == (Asked{ 'l', frame.Id(), 9000, 3 }));
        CHECK(drawing->Level(frame, 5) == one.drawn && g_asked == (Asked{ 'l', frame.Id(), 5, 0 }));
        CHECK(drawing->SubLevel(frame, -128) == one.drawn && g_asked == (Asked{ 's', frame.Id(), -128, 0 }));
        const DrawingPicture part = DrawingPicture().Part(0.25f, 0.5f, 0.75f, 1).Margins(1, 2, 3, 4).Repeats(Drawing::RepeatY).Scale(0.5f);
        CHECK(drawing->Picture(frame, part) == one.drawn && g_asked == (Asked{ 'p', frame.Id(), 0, 0 }) && g_pictured);
        CHECK(g_picture.structSize == sizeof(WXL_DrawingPicture) && g_picture.flags == WXL_PICTURE_REPEAT_Y && g_picture.reserved == 0);
        CHECK(g_picture.left == 0.25f && g_picture.right == 0.5f && g_picture.top == 0.75f && g_picture.bottom == 1 && g_picture.scale == 0.5f);
        CHECK(g_picture.marginLeft == 1 && g_picture.marginTop == 2 && g_picture.marginRight == 3 && g_picture.marginBottom == 4);
        CHECK(drawing->Picture(frame, {}) == one.drawn && g_pictured && g_picture.left == 0 && g_picture.top == 0 && g_picture.right == 1 &&
              g_picture.bottom == 1 && g_picture.scale == 1 && g_picture.marginLeft == 0 && g_picture.flags == 0);
        CHECK(drawing->NoPicture(frame) == one.drawn && g_asked.what == 'p' && !g_pictured);
        CHECK(drawing->Turn(frame, -0.25f) == one.drawn && g_asked == (Asked{ 't', frame.Id(), 0, 0 }) && g_turn[0] == -0.25f && g_turn[1] == 0.5f && g_turn[2] == 0.5f);
        CHECK(drawing->Turn(frame, 1, 2, -3) == one.drawn && g_turn[0] == 1 && g_turn[1] == 2 && g_turn[2] == -3);

        const Widget other(nullptr, 0x200000003ull);
        CHECK(drawing->Masks(frame, { other, { frame, WXL_MASK_REPEATS }, { other, WXL_MASK_LAST_PIXEL, WXL_MASK_ALL_SHOWS } }) == one.drawn);
        CHECK(g_asked == (Asked{ 'm', frame.Id(), 3, 0 }) && g_masks[0].texture == other.Id() && g_masks[1].texture == frame.Id() && g_masks[2].texture == other.Id());
        CHECK(g_masks[0].outsideX == 3 && g_masks[0].outsideY == 3 && g_masks[1].outsideX == 1 && g_masks[1].outsideY == 1 && g_masks[2].outsideX == 0 && g_masks[2].outsideY == 2);
        for (const WXL_DrawingMask& mask : g_masks) CHECK(mask.structSize == sizeof(WXL_DrawingMask) && mask.reserved == 0);
        const DrawingMask list[] = { other, frame };
        CHECK(drawing->Masks(frame, list) == one.drawn && g_asked.number == 2 && g_maskArray == list);
        CHECK(drawing->NoMasks(frame) == one.drawn && g_asked == (Asked{ 'm', frame.Id(), 0, 0 }));
        CHECK(drawing->Effect(frame, DrawingEffect().Grey(0.5f).Sharp(0.25f).Sweep(0.125f, 0.75f, 0.0625f).Edges(1, 2, 3, 4)) == one.drawn);
        CHECK(g_asked == (Asked{ 'e', frame.Id(), 0, 0 }) && g_effected && g_effect.structSize == sizeof(WXL_DrawingEffect) && g_effect.flags == 0 && g_effect.reserved == 0);
        CHECK(g_effect.grey == 0.5f && g_effect.sharp == 0.25f && g_effect.angleFrom == 0.125f && g_effect.angleTo == 0.75f && g_effect.angleSoft == 0.0625f);
        CHECK(g_effect.softLeft == 1 && g_effect.softTop == 2 && g_effect.softRight == 3 && g_effect.softBottom == 4);
        CHECK(drawing->Effect(frame, DrawingEffect().Edges(5)) == one.drawn && g_effect.softLeft == 5 && g_effect.softBottom == 5 && g_effect.grey == 0 &&
              g_effect.sharp == 0 && g_effect.angleFrom == 0 && g_effect.angleTo == 1 && g_effect.angleSoft == 0);
        CHECK(drawing->NoEffect(frame) == one.drawn && g_asked.what == 'e' && !g_effected);
        CHECK(drawing->OwnDrawing(frame, false) == one.drawn && g_asked == (Asked{ 'o', frame.Id(), 0, 0 }) && drawing->OwnDrawing(frame, true) == one.drawn && g_asked.number == 1);

        CHECK(drawing->Animation(frame, DrawingAnimation(WXL_ANIMATE_COLOUR, other).From(1, 2, 3, 4).To(5, 6, 7, 8).Origin(9, -10).Adds().Sheet(4, 3, 11)) == one.drawn);
        CHECK(g_asked == (Asked{ 'a', frame.Id(), 0, 0 }) && g_changed && g_change.structSize == sizeof(WXL_DrawingAnimation) && g_change.property == 8 && g_change.target == other.Id());
        for (int i = 0; i < 4; ++i) CHECK(g_change.from[i] == float(1 + i) && g_change.to[i] == float(5 + i));
        CHECK(g_change.originX == 9 && g_change.originY == -10 && g_change.flags == WXL_ANIMATION_ADD && g_change.columns == 4 && g_change.rows == 3 && g_change.frames == 11);
        CHECK(drawing->Animation(frame, DrawingAnimation(WXL_ANIMATE_FRAMES).Sheet(4, 3)) == one.drawn && g_change.target == 0 && g_change.frames == 12 && g_change.flags == 0 &&
              g_change.originX == 0.5f && g_change.originY == 0.5f && g_change.from[0] == 0 && g_change.to[3] == 0);
        CHECK(drawing->NoAnimation(frame) == one.drawn && g_asked.what == 'a' && !g_changed);
        CHECK(drawing->KeepAlpha(frame) == one.drawn && g_asked == (Asked{ 'g', frame.Id(), 0, 1 }) && drawing->KeepAlpha(frame, false) == one.drawn && g_asked.flags == 0);
        CHECK(drawing->GroupEnd(frame, Drawing::LastAlpha | Drawing::LastFrames) == one.drawn && g_asked == (Asked{ 'g', frame.Id(), 0, 3 }));
        CHECK(drawing->GroupEnd(frame, Drawing::LastFrames) == one.drawn && g_asked.flags == 2 && drawing->GroupEnd(frame, 0) == one.drawn && g_asked.flags == 0);

        CHECK(drawing->Text(frame, DrawingText().Lines(3).Scale(1.5f).Fade(10, 5)) == one.drawn && g_asked == (Asked{ 'x', frame.Id(), 0, 0 }) && g_texted);
        CHECK(g_text.structSize == sizeof(WXL_DrawingText) && g_text.maxLines == 3 && g_text.scale == 1.5f && g_text.fadeStart == 10 && g_text.fadeLength == 5 && g_text.flags == 0);
        CHECK(drawing->Text(frame, {}) == one.drawn && g_text.maxLines == 0 && g_text.scale == 1 && g_text.fadeStart == -1 && g_text.fadeLength == 0);
        CHECK(drawing->NoText(frame) == one.drawn && g_asked.what == 'x' && !g_texted);
        CHECK(drawing->Look(frame, Drawing::OwnAlpha | Drawing::Flat | Drawing::WholePixels) == one.drawn && g_asked == (Asked{ 'k', frame.Id(), 0, 7 }));
        CHECK(drawing->Scale(frame, 0.25f) == one.drawn && g_asked == (Asked{ 'z', frame.Id(), 0, 0 }) && g_scale == 0.25f);

        CHECK(drawing->Animation(frame, DrawingAnimation(WXL_ANIMATE_ALPHA).To(1).HoldsStart()) == one.drawn &&
              g_change.flags == WXL_ANIMATION_HOLD_START);
        CHECK(drawing->Animation(frame, DrawingAnimation(WXL_ANIMATE_ALPHA).HoldsStart().Adds()) == one.drawn &&
              g_change.flags == (WXL_ANIMATION_HOLD_START | WXL_ANIMATION_ADD));
        CHECK(drawing->PlayFrom(frame, 2.5f) == one.drawn && g_asked == (Asked{ 'f', frame.Id(), 0, 0 }) && g_seconds == 2.5f);

        DrawingCorners corners;
        for (uint32_t i = 0; i < 5; ++i) corners.Move(i, float(i + 1), -float(i + 1)); // there is no fifth
        CHECK(drawing->Corners(frame, corners) == one.drawn && g_asked == (Asked{ 'q', frame.Id(), 0, 0 }) && g_cornered);
        for (int i = 0; i < 4; ++i) CHECK(g_corners[2 * i] == float(i + 1) && g_corners[2 * i + 1] == -float(i + 1));
        CHECK(drawing->Corners(frame, {}) == one.drawn && g_cornered &&
              std::all_of(g_corners, g_corners + 8, [](float x) { return x == 0; }));
        g_asked = Asked{};
        CHECK(drawing->NoCorners(frame) == one.drawn && g_asked.what == 'q' && !g_cornered);
    }

    // A core whose table ends before one of those that came after the first: it is not called.
    g_answer = WXL_DRAWING_DONE;
    g_asked  = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Corners);
    CHECK(drawing->Corners(frame, {}) == Drawn::Refused && drawing->NoCorners(frame) == Drawn::Refused && g_asked == Asked{} &&
          drawing->PlayFrom(frame, 2) == Drawn::Done && g_asked.what == 'f');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, PlayFrom);
    CHECK(drawing->PlayFrom(frame, 1) == Drawn::Refused && g_asked == Asked{} && drawing->Scale(frame, 2) == Drawn::Done &&
          g_asked.what == 'z');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Scale);
    CHECK(drawing->Scale(frame, 2) == Drawn::Refused && g_asked == Asked{} && drawing->Look(frame, 1) == Drawn::Done && g_asked.what == 'k');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Look);
    CHECK(drawing->Look(frame, 1) == Drawn::Refused && g_asked == Asked{} && drawing->NoText(frame) == Drawn::Done && g_asked.what == 'x');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Text);
    CHECK(drawing->NoText(frame) == Drawn::Refused && drawing->Text(frame, {}) == Drawn::Refused && g_asked == Asked{} && drawing->KeepAlpha(frame) == Drawn::Done && g_asked.what == 'g');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, GroupEnd);
    CHECK(drawing->KeepAlpha(frame) == Drawn::Refused && drawing->GroupEnd(frame, 3) == Drawn::Refused && g_asked == Asked{} && drawing->NoAnimation(frame) == Drawn::Done && g_asked.what == 'a');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Animation);
    CHECK(drawing->NoAnimation(frame) == Drawn::Refused && drawing->Animation(frame, DrawingAnimation(WXL_ANIMATE_TURN)) == Drawn::Refused && g_asked == Asked{} &&
          drawing->OwnDrawing(frame, true) == Drawn::Done && g_asked.what == 'o');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, OwnDrawing);
    CHECK(drawing->OwnDrawing(frame, true) == Drawn::Refused && g_asked == Asked{} && drawing->NoEffect(frame) == Drawn::Done && g_asked.what == 'e');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Effect);
    CHECK(drawing->NoEffect(frame) == Drawn::Refused && drawing->Effect(frame, {}) == Drawn::Refused && g_asked == Asked{} && drawing->NoMasks(frame) == Drawn::Done && g_asked.what == 'm');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Masks);
    CHECK(drawing->NoMasks(frame) == Drawn::Refused && drawing->Masks(frame, { frame }) == Drawn::Refused && g_asked == Asked{} && drawing->Turn(frame, 0) == Drawn::Done && g_asked.what == 't');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Turn);
    CHECK(drawing->Turn(frame, 0.5f) == Drawn::Refused && g_asked == Asked{} && drawing->NoPicture(frame) == Drawn::Done && g_asked.what == 'p');
    g_asked = Asked{};
    g_drawing.structSize = offsetof(WXL_DrawingApi, Picture);
    CHECK(drawing->Picture(frame, {}) == Drawn::Refused && drawing->NoPicture(frame) == Drawn::Refused && g_asked == Asked{});
    CHECK(drawing->SubLevel(frame, 1) == Drawn::Done && g_asked.what == 's');

    std::printf("drawing-check: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
