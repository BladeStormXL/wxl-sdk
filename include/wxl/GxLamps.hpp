// SPDX-License-Identifier: GPL-3.0-or-later
// GxLamps: the wxl.gxlamps service in C++.
//
//     static const Service<GxLamps> service;
//     const GxLamps* lamps = service.Get();
//     if (lamps && lamps->Available())  /* before the ground's frame */
//     {
//         std::vector<WXL_GxLamp> list;
//         list.push_back(GxLamps::Lamp(place, colour, start, end));
//         list.push_back(GxLamps::Cone(place, colour, start, end, direction, inner, outer));
//         lamps->Tell(WXL_GX_LAMPS_SOURCE_BUILDINGS, list.data(), uint32_t(list.size()));  /* the same list again is not sent */
//     }
//
// The colours are in linear light, times the strength.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/GxLamps.h"

#include <cstdint>
#include <cstring>

namespace wxl
{
    /// The lamps of the world by who has them, which a renderer that draws the GX stream itself publishes.
    class GxLamps
    {
    public:
        GxLamps() = default;
        explicit GxLamps(const WXL_GxLampsApi* api) : m_api(api) {}

        /// The C table.
        const WXL_GxLampsApi* Table() const { return m_api; }

        /// True while the renderer lights with the lamps in this session.
        bool Available() const { return m_api->Available() != 0; }

        /// The renderer's session: with another one than before, every list is gone.
        uint32_t Session() const { return m_api->Session(); }

        /// The lamps of a source, in place of those it had. WXL_GX_LAMPS_OK, or why it keeps those (LastError() says more of an
        /// INVALID).
        uint32_t Tell(uint32_t source, const WXL_GxLamp* lamps, uint32_t count) const { return m_api->Tell(source, lamps, sizeof(WXL_GxLamp), count); }
        /// The source has none.
        uint32_t    None(uint32_t source) const { return Tell(source, nullptr, 0); }
        const char* LastError() const { return m_api->LastError(); }

        /// A lamp that shines on all sides and lights all there is.
        static WXL_GxLamp Lamp(const float (&place)[3], const float (&colour)[3], float start, float end)
        {
            WXL_GxLamp lamp;
            std::memset(&lamp, 0, sizeof lamp);
            std::memcpy(lamp.place, place, sizeof lamp.place);
            std::memcpy(lamp.colour, colour, sizeof lamp.colour);
            lamp.start = start;
            lamp.end   = end;
            return lamp;
        }

        /// One that shines in a cone around @p direction, of length 1; the angles from it in radians.
        static WXL_GxLamp Cone(const float (&place)[3], const float (&colour)[3], float start, float end, const float (&direction)[3], float innerAngle,
                               float outerAngle, float edgePower = 1.0f)
        {
            WXL_GxLamp lamp = Lamp(place, colour, start, end);
            lamp.flags      = WXL_GX_LAMP_CONE;
            std::memcpy(lamp.direction, direction, sizeof lamp.direction);
            lamp.innerAngle = innerAngle;
            lamp.outerAngle = outerAngle;
            lamp.edgePower  = edgePower;
            return lamp;
        }

        /// @p lamp carried by who is in the ball of @p reach yards around @p middle, and is not lit by it.
        static WXL_GxLamp CarriedBy(WXL_GxLamp lamp, const float (&middle)[3], float reach)
        {
            std::memcpy(lamp.bearerPlace, middle, sizeof lamp.bearerPlace);
            lamp.bearerReach = reach;
            return lamp;
        }

    private:
        const WXL_GxLampsApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::GxLamps>
{
    using Table                           = WXL_GxLampsApi;
    static constexpr const char* kName    = WXL_GX_LAMPS_API_NAME;
    static constexpr uint32_t    kVersion = WXL_GX_LAMPS_API_VERSION;
};
