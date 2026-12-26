// SPDX-License-Identifier: GPL-3.0-or-later
// PlaceLight: the light and the client's own fog of the place where the camera is, as a frame of wxl.gxground and one of
// wxl.gxbuilding take them. One code for both, so that a wall and the ground at its foot are never lit apart.
//
//     const auto& day = *reinterpret_cast<const DNInfo*>(wxl::offsets::DayNight::g_dnInfo);
//     FillPlaceLight(day.m_light1, light ? &state : nullptr, frame);      // or a WXL_GxBuildingLight
//     WXL_GxGroundFog fog;
//     if (FillClientFog(day.m_fog, fog)) { /* its only fog, unless a pass of the screen fogs the solid world */ }
//
// Of the client's two lights of the day (DNInfo), the second is the one its world is drawn with. Each update gives both the colours
// of the hour and of the weather (0x007EE750); then only the second is darkened under a liquid and mixed with a flash (0x007F3230)
// and lessened by the sun's glare (0x007816F0), which copies it into the light of the world. The first is the minimap's
// (0x00581E80), and its direction is the one of the update before: the second's is turned after the copy (0x007EEA90).
//
// The client's structures are the caller's: a type with the client's members m_dir, m_diffuse and m_ambient (DNLightState),
// or m_color, m_start, m_end and m_density (DNFogInfo), a colour with b, g, r and a, a direction with x, y and z.

#pragma once

#include "wxl/GxGround.hpp"
#include "wxl/abi/GxBuilding.h"
#include "wxl/abi/Light.h"

#include <algorithm>
#include <cmath>

namespace wxl
{
    namespace detail
    {
        template <class ClientColour>
        void PlaceColour(const ClientColour& from, float (&to)[3])
        {
            to[0] = static_cast<float>(from.r) / 255.0f;
            to[1] = static_cast<float>(from.g) / 255.0f;
            to[2] = static_cast<float>(from.b) / 255.0f;
        }

        inline float FollowMain(float value, float main, float shown)
        {
            return main > 0.0f ? std::clamp(value * shown / main, 0.0f, 1.0f) : shown;
        }

        /// An ambient colour of the table, or the main one where the table has none.
        inline void PlaceAmbient(const WXL_LightRgb& own, const WXL_LightRgb& main, const float (&shown)[3], float (&to)[3])
        {
            const bool none = own.r <= 0.0f && own.g <= 0.0f && own.b <= 0.0f;
            to[0] = none ? shown[0] : FollowMain(own.r, main.r, shown[0]);
            to[1] = none ? shown[1] : FollowMain(own.g, main.g, shown[1]);
            to[2] = none ? shown[2] : FollowMain(own.b, main.b, shown[2]);
        }
    }

    /// The sun and the three ambient colours, as the client's tables store them. `light` is DNInfo::m_light1. `state`, the retail
    /// light at the camera, has the horizon's and the ground's beside its main ambient colour (null: none), all three of the hour
    /// and of clear weather: they follow what the client made of the main one since (in a storm, under a liquid, in the sun's
    /// glare, a flash), by the share it left of each channel. Without them the main one three times.
    /// `to` is a WXL_GxGroundFrame or a WXL_GxBuildingLight; nothing else of it is written.
    template <class ClientLight, class To>
    void FillPlaceLight(const ClientLight& light, const WXL_LightState* state, To& to)
    {
        // DNLightState::m_dir is the way the light travels: the client's programs take it with its sign turned.
        const auto& d = light.m_dir;
        const float length = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        const float scale = std::isfinite(length) && length > 1e-6f ? 1.0f / length : 0.0f;
        to.sunDirection[0] = scale > 0.0f ? d.x * scale : 0.0f;
        to.sunDirection[1] = scale > 0.0f ? d.y * scale : 0.0f;
        to.sunDirection[2] = scale > 0.0f ? d.z * scale : 0.0f;
        detail::PlaceColour(light.m_diffuse, to.sunColour);
        detail::PlaceColour(light.m_ambient, to.skyAmbient);
        const WXL_LightRgb none = {};
        const bool there = state && state->valid;
        detail::PlaceAmbient(there ? state->horizonAmbient : none, there ? state->ambient : none, to.skyAmbient, to.horizonAmbient);
        detail::PlaceAmbient(there ? state->groundAmbient : none, there ? state->ambient : none, to.skyAmbient, to.groundAmbient);
    }

    /// The client's fog as the older kind of a ground fog: a line from its start to its end raised to its rate, one colour.
    /// False when it hides nothing.
    template <class ClientFog>
    bool FillClientFog(const ClientFog& client, WXL_GxGroundFog& fog)
    {
        const bool hides = std::isfinite(client.m_start) && std::isfinite(client.m_end) && std::isfinite(client.m_density) &&
                           client.m_end > 0.0f && client.m_end > client.m_start && client.m_density > 0.0f;
        if (!hides)
            return false;
        fog = GxGround::Fog();
        fog.flags = WXL_GX_GROUND_FOG_OLDER;
        fog.start = client.m_start;
        fog.end = client.m_end;
        fog.power = client.m_density;
        for (float(*colour)[3] : {&fog.nearColour, &fog.farColour, &fog.upperNearColour, &fog.upperFarColour})
            detail::PlaceColour(client.m_color, *colour);
        return true;
    }
}
