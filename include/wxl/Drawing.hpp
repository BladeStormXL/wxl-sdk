// SPDX-License-Identifier: GPL-3.0-or-later
// Drawing: the wxl.drawing service in C++, what the client can draw for the interface beside its own methods.
//
//     Service<Drawing> drawing;
//     if (!drawing || !drawing->Can(WXL_DRAWING_CLIPPING)) return; // a client without it: draw by other means
//     const Drawn answer = drawing->Clip(frame, Drawing::Children | Drawing::Own | Drawing::Mouse);
//     if (answer == Drawn::Blocked) ...; // an addon asked in combat, on a protected frame: only after the combat

#pragma once

#include "wxl/Script.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Drawing.h"

#include <cstdint>
#include <initializer_list>
#include <span>

namespace wxl
{
    /// What a call of Drawing answers; wxl/abi/Drawing.h says when. Refused and Blocked both changed nothing: Blocked alone may be
    /// asked again, by a script, once the combat is over.
    enum class Drawn : int
    {
        Blocked = WXL_DRAWING_BLOCKED,
        Refused = WXL_DRAWING_REFUSED,
        Done    = WXL_DRAWING_DONE,
    };

    /// How far the corners of a texture are from their places, in its units, y up. As made here: at rest. Keep one for each texture whose
    /// corners move one by one: a call gives all four.
    ///
    ///     drawing->Corners(half, DrawingCorners().Move(WXL_CORNER_UPPER_LEFT, 32, 0).Move(WXL_CORNER_LOWER_LEFT, 32, 0));
    struct DrawingCorners
    {
        float offsets[8] = {};

        /// One of WXL_CORNER_*; another is left alone.
        DrawingCorners& Move(uint32_t corner, float x, float y)
        {
            if (corner <= WXL_CORNER_LOWER_RIGHT) offsets[corner * 2] = x, offsets[corner * 2 + 1] = y;
            return *this;
        }
    };

    /// What a texture shows of its file: wxl/abi/Drawing.h says what each member is. As made here: the whole file, stretched.
    struct DrawingPicture : WXL_DrawingPicture
    {
        DrawingPicture() : WXL_DrawingPicture{ sizeof(WXL_DrawingPicture), 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0 } {}

        /// A part of the file, 0 to 1, in the order of SetTexCoord.
        DrawingPicture& Part(float l, float r, float t, float b) { return left = l, right = r, top = t, bottom = b, *this; }
        /// Borders in pixels of the file: one for all four sides, or each.
        DrawingPicture& Margins(float all) { return Margins(all, all, all, all); }
        DrawingPicture& Margins(float l, float t, float r, float b) { return marginLeft = l, marginTop = t, marginRight = r, marginBottom = b, *this; }
        /// Repeated instead of stretched: Drawing::RepeatX, Drawing::RepeatY.
        DrawingPicture& Repeats(uint32_t which) { return flags = which, *this; }
        /// Units of the interface for one pixel of the file.
        DrawingPicture& Scale(float units) { return scale = units, *this; }
    };

    /// One mask of a texture: another texture, and what holds beside its rectangle, WXL_MASK_*; as made here, nothing shows there.
    struct DrawingMask : WXL_DrawingMask
    {
        DrawingMask(const Widget& mask, uint32_t outside = WXL_MASK_NOTHING_SHOWS) : DrawingMask(mask, outside, outside) {}
        DrawingMask(const Widget& mask, uint32_t across, uint32_t down)
            : WXL_DrawingMask{ sizeof(WXL_DrawingMask), across, down, 0, mask.Id() } {}
    };
    static_assert(sizeof(DrawingMask) == sizeof(WXL_DrawingMask), "an array of them is one of the C struct");

    /// How a texture is drawn: wxl/abi/Drawing.h says what each member is. As made here: as a stock one.
    struct DrawingEffect : WXL_DrawingEffect
    {
        DrawingEffect() : WXL_DrawingEffect{ sizeof(WXL_DrawingEffect), 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0 } {}

        /// 0 its colours to 1 all grey.
        DrawingEffect& Grey(float amount) { return grey = amount, *this; }
        /// 0 smooth to 1 clean squares.
        DrawingEffect& Sharp(float amount) { return sharp = amount, *this; }
        /// The part that is drawn, in turns, clockwise from the top; `soft` is the width of the fade at both ends.
        DrawingEffect& Sweep(float from, float to, float soft = 0) { return angleFrom = from, angleTo = to, angleSoft = soft, *this; }
        /// Soft edges in units of the interface: one for all four sides, or each.
        DrawingEffect& Edges(float all) { return Edges(all, all, all, all); }
        DrawingEffect& Edges(float l, float t, float r, float b) { return softLeft = l, softTop = t, softRight = r, softBottom = b, *this; }
    };

    /// What an animation does in place of what its class does: wxl/abi/Drawing.h says what each member is.
    ///
    ///     drawing->Animation(animation, DrawingAnimation(WXL_ANIMATE_TURN, arrow).To(1)); // once around its middle
    struct DrawingAnimation : WXL_DrawingAnimation
    {
        /// WXL_ANIMATE_*, and what it changes; without a target, what the group is on. As made here: all numbers 0, around the middle.
        explicit DrawingAnimation(uint32_t what, const Widget& on = {})
            : WXL_DrawingAnimation{ sizeof(WXL_DrawingAnimation), what, on.Id(), {}, {}, 0.5f, 0.5f, 0, 0, 0, 0 } {}

        /// The numbers at the start and at the end, as many as the property has.
        DrawingAnimation& From(float a, float b = 0, float c = 0, float d = 0) { return from[0] = a, from[1] = b, from[2] = c, from[3] = d, *this; }
        DrawingAnimation& To(float a, float b = 0, float c = 0, float d = 0) { return to[0] = a, to[1] = b, to[2] = c, to[3] = d, *this; }
        /// The point that stays in place, 0, 0 the upper left of the target.
        DrawingAnimation& Origin(float x, float y) { return originX = x, originY = y, *this; }
        /// It adds to what the target has, in place of replacing it.
        DrawingAnimation& Adds() { return flags |= WXL_ANIMATION_ADD, *this; }
        /// Of an alpha: the target has the first one while the animation waits for its start.
        DrawingAnimation& HoldsStart() { return flags |= WXL_ANIMATION_HOLD_START, *this; }
        /// The cells of a sheet, and how many of them are used; 0: all.
        DrawingAnimation& Sheet(uint32_t across, uint32_t down, uint32_t used = 0) { return columns = across, rows = down, frames = used ? used : across * down, *this; }
    };

    /// How a text is laid out: wxl/abi/Drawing.h says what each member is. As made here: no limit, the stock size, no fade.
    struct DrawingText : WXL_DrawingText
    {
        DrawingText() : WXL_DrawingText{ sizeof(WXL_DrawingText), 0, 1, -1, 0, 0 } {}

        /// Lines at most, the last one with "..." when there are more; 0: no limit.
        DrawingText& Lines(uint32_t most) { return maxLines = most, *this; }
        /// Times the height of the font.
        DrawingText& Scale(float times) { return scale = times, *this; }
        /// From the letter `first`, counted from 0, to nothing over `length` letters.
        DrawingText& Fade(int32_t first, int32_t length) { return fadeStart = first, fadeLength = length, *this; }
    };

    /// `Service<Drawing> drawing;`. Absent on a client that draws nothing more. The functions are
    /// those of wxl/abi/Drawing.h, on the main thread; what was set cannot be read back.
    class Drawing
    {
    public:
        /// For Clip.
        static constexpr uint32_t Children = WXL_CLIP_CHILDREN, Own = WXL_CLIP_OWN, Mouse = WXL_CLIP_MOUSE;
        /// For DrawingPicture::flags.
        static constexpr uint32_t RepeatX = WXL_PICTURE_REPEAT_X, RepeatY = WXL_PICTURE_REPEAT_Y;
        /// For Level: what no longer follows the parent.
        static constexpr uint32_t LevelFixed = WXL_LEVEL_FIXED, StrataFixed = WXL_STRATA_FIXED;
        /// For Look.
        static constexpr uint32_t OwnAlpha = WXL_LOOK_OWN_ALPHA, Flat = WXL_LOOK_FLAT, WholePixels = WXL_LOOK_WHOLE_PIXELS;
        /// For GroupEnd.
        static constexpr uint32_t LastAlpha = WXL_GROUP_KEEP_ALPHA, LastFrames = WXL_GROUP_KEEP_FRAMES;

        Drawing() = default;
        explicit Drawing(const WXL_DrawingApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_DrawingApi* Table() const { return m_api; }

        /// Whether this client can do the thing of that name, WXL_DRAWING_CLIPPING or another.
        bool Can(const char* what) const { return m_api && m_api->Can(what) != 0; }

        /// Cuts what a frame holds to its rectangle; 0: the stock state.
        Drawn Clip(const Widget& frame, uint32_t flags) const
        {
            return m_api ? Answer(m_api->Clip(frame.Id(), flags)) : Drawn::Refused;
        }
        /// The level of a frame, 0 to 10000. Without a flag it follows its parent, as a stock frame does.
        Drawn Level(const Widget& frame, int32_t level, uint32_t flags = 0) const
        {
            return m_api ? Answer(m_api->Level(frame.Id(), level, flags)) : Drawn::Refused;
        }
        /// The order of a texture or a text inside its layer, -128 to 127; 0: the stock state.
        Drawn SubLevel(const Widget& region, int32_t subLevel) const
        {
            return m_api ? Answer(m_api->SubLevel(region.Id(), subLevel)) : Drawn::Refused;
        }

        /// What a texture shows of its file.
        Drawn Picture(const Widget& texture, const DrawingPicture& picture) const
        {
            return Has(&WXL_DrawingApi::Picture) ? Answer(m_api->Picture(texture.Id(), &picture)) : Drawn::Refused;
        }
        /// The coordinates of the scripts again.
        Drawn NoPicture(const Widget& texture) const
        {
            return Has(&WXL_DrawingApi::Picture) ? Answer(m_api->Picture(texture.Id(), nullptr)) : Drawn::Refused;
        }
        /// Turns the shape of a texture, clockwise, 0.25 a quarter, around a point of its rectangle, the middle unless said; 0: the
        /// stock state.
        Drawn Turn(const Widget& texture, float turns, float originX = 0.5f, float originY = 0.5f) const
        {
            return Has(&WXL_DrawingApi::Turn) ? Answer(m_api->Turn(texture.Id(), turns, originX, originY)) : Drawn::Refused;
        }

        /// The masks of a texture, up to WXL_MASKS_MAX, in place of those it had. Give each an alpha of 0: it is drawn as an ordinary
        /// texture once it is in no list.
        Drawn Masks(const Widget& texture, std::span<const DrawingMask> masks) const
        {
            if (!Has(&WXL_DrawingApi::Masks)) return Drawn::Refused;
            return Answer(m_api->Masks(texture.Id(), masks.data(), static_cast<uint32_t>(masks.size())));
        }
        Drawn Masks(const Widget& texture, std::initializer_list<DrawingMask> masks) const
        {
            return Masks(texture, std::span<const DrawingMask>(masks.begin(), masks.size()));
        }
        /// None any more.
        Drawn NoMasks(const Widget& texture) const { return Masks(texture, std::span<const DrawingMask>()); }

        /// Grey, sharp pixels, a sweep and soft edges. Without the programs of newer files a sweep shows the whole texture: ask
        /// Can(WXL_DRAWING_EFFECTS) when a window is made, and keep the stock look while it answers false.
        Drawn Effect(const Widget& texture, const DrawingEffect& effect) const
        {
            return Has(&WXL_DrawingApi::Effect) ? Answer(m_api->Effect(texture.Id(), &effect)) : Drawn::Refused;
        }
        Drawn NoEffect(const Widget& texture) const
        {
            return Has(&WXL_DrawingApi::Effect) ? Answer(m_api->Effect(texture.Id(), nullptr)) : Drawn::Refused;
        }

        /// Whether a cooldown or a status bar draws its shade or its bar itself; true: the stock state.
        Drawn OwnDrawing(const Widget& frame, bool on) const
        {
            return Has(&WXL_DrawingApi::OwnDrawing) ? Answer(m_api->OwnDrawing(frame.Id(), on)) : Drawn::Refused;
        }

        /// What an animation does, on a target of any parent, in place of what its class does.
        Drawn Animation(const Widget& animation, const DrawingAnimation& change) const
        {
            return Has(&WXL_DrawingApi::Animation) ? Answer(m_api->Animation(animation.Id(), &change)) : Drawn::Refused;
        }
        /// What its class does again.
        Drawn NoAnimation(const Widget& animation) const
        {
            return Has(&WXL_DrawingApi::Animation) ? Answer(m_api->Animation(animation.Id(), nullptr)) : Drawn::Refused;
        }
        /// What stays when a group ends, LastAlpha, LastFrames; 0: the stock state. An older client refuses LastFrames, alone or with
        /// the other, and changes nothing: ask LastAlpha alone then.
        Drawn GroupEnd(const Widget& group, uint32_t flags) const
        {
            return Has(&WXL_DrawingApi::GroupEnd) ? Answer(m_api->GroupEnd(group.Id(), flags)) : Drawn::Refused;
        }
        /// LastAlpha alone, or the stock state.
        Drawn KeepAlpha(const Widget& group, bool keep = true) const { return GroupEnd(group, keep ? LastAlpha : 0); }

        /// Plays a group from `seconds` after its start, 0 to 86400: Play of the scripts, with its OnPlay inside the call. Refused for one
        /// that plays or is paused.
        Drawn PlayFrom(const Widget& group, float seconds) const
        {
            return Has(&WXL_DrawingApi::PlayFrom) ? Answer(m_api->PlayFrom(group.Id(), seconds)) : Drawn::Refused;
        }

        /// The lines, the size and the fade of a text.
        Drawn Text(const Widget& string, const DrawingText& text) const
        {
            return Has(&WXL_DrawingApi::Text) ? Answer(m_api->Text(string.Id(), &text)) : Drawn::Refused;
        }
        Drawn NoText(const Widget& string) const
        {
            return Has(&WXL_DrawingApi::Text) ? Answer(m_api->Text(string.Id(), nullptr)) : Drawn::Refused;
        }
        /// The whole look of a widget, OwnAlpha, Flat, WholePixels; 0: the stock state. Blocked only when Flat would change.
        Drawn Look(const Widget& widget, uint32_t flags) const
        {
            return Has(&WXL_DrawingApi::Look) ? Answer(m_api->Look(widget.Id(), flags)) : Drawn::Refused;
        }
        /// Moves the corners of a texture, all four at once; its rectangle stays, for the scripts and for what is anchored to it.
        Drawn Corners(const Widget& texture, const DrawingCorners& corners) const
        {
            return Has(&WXL_DrawingApi::Corners) ? Answer(m_api->Corners(texture.Id(), corners.offsets)) : Drawn::Refused;
        }
        /// Its stock shape again.
        Drawn NoCorners(const Widget& texture) const
        {
            return Has(&WXL_DrawingApi::Corners) ? Answer(m_api->Corners(texture.Id(), nullptr)) : Drawn::Refused;
        }
        /// The scale of a texture or a text, times that of its frame; 1: the stock state.
        Drawn Scale(const Widget& region, float scale) const
        {
            return Has(&WXL_DrawingApi::Scale) ? Answer(m_api->Scale(region.Id(), scale)) : Drawn::Refused;
        }

    private:
        /// Whether the table goes as far as a member that came after the first ones.
        template <class Member>
        bool Has(Member WXL_DrawingApi::* member) const
        {
            if (!m_api) return false;
            const auto place = reinterpret_cast<const char*>(&(m_api->*member)) - reinterpret_cast<const char*>(m_api);
            return m_api->structSize >= place + sizeof(Member);
        }
        static Drawn Answer(int answer) { return static_cast<Drawn>(answer); }

        const WXL_DrawingApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Drawing>
{
    using Table                           = WXL_DrawingApi;
    static constexpr const char* kName    = WXL_DRAWING_API_NAME;
    static constexpr uint32_t    kVersion = WXL_DRAWING_API_VERSION;
};
