// SPDX-License-Identifier: GPL-3.0-or-later
// Drawing: the wxl.drawing service in C++, what the client can draw for the interface beside its own methods.
//
//     Service<Drawing> drawing;
//     if (!drawing || !drawing->Can(WXL_DRAWING_CLIPPING)) return; // a 32-bit client: draw by other means
//     const Drawn answer = drawing->Clip(frame, Drawing::Children | Drawing::Own | Drawing::Mouse);
//     if (answer == Drawn::Blocked) ...; // an addon asked in combat, on a protected frame: only after the combat

#pragma once

#include "wxl/Script.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Drawing.h"

#include <cstdint>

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

    /// `Service<Drawing> drawing;`. Absent on a 32-bit client, and on a 64-bit one that draws nothing more. The functions are
    /// those of wxl/abi/Drawing.h, on the main thread; what was set cannot be read back.
    class Drawing
    {
    public:
        /// For Clip.
        static constexpr uint32_t Children = WXL_CLIP_CHILDREN, Own = WXL_CLIP_OWN, Mouse = WXL_CLIP_MOUSE;
        /// For Level: what no longer follows the parent.
        static constexpr uint32_t LevelFixed = WXL_LEVEL_FIXED, StrataFixed = WXL_STRATA_FIXED;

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

    private:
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
