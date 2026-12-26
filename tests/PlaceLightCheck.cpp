// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-place-light-check.exe: the light of a ground frame and that of the buildings are the same bytes for one place, with and
// without the retail light; the client's fog as a ground fog.

#include "wxl/GxBuilding.hpp"
#include "wxl/PlaceLight.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    // The client's structures as far as they are read.
    struct Colour { uint8_t b, g, r, a; };
    struct Direction { float x, y, z; };
    struct DayLight { Direction m_dir; Colour m_diffuse, m_ambient; };
    struct DayFog { Colour m_color; float m_start, m_end, m_density; };

    bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

    /// Both take the same light: 15 numbers, the first ones of a building's.
    WXL_GxBuildingLight Both(const DayLight& light, const WXL_LightState* state)
    {
        WXL_GxGroundFrame ground = wxl::GxGround::MakeFrame();
        WXL_GxBuildingLight building = wxl::GxBuilding::Light();
        wxl::FillPlaceLight(light, state, ground);
        wxl::FillPlaceLight(light, state, building);
        CHECK(std::memcmp(ground.sunDirection, building.sunDirection, 15 * sizeof(float)) == 0);
        CHECK(building.fogCount == 0u && !building.fogs && building.fogBytes == sizeof(WXL_GxGroundFog));
        return building;
    }

    void Light()
    {
        const DayLight light = {{0.0f, 3.0f, -4.0f}, {0, 51, 255, 7}, {0, 102, 51, 9}};
        const WXL_GxBuildingLight plain = Both(light, nullptr);
        CHECK(plain.sunDirection[0] == 0.0f && Near(plain.sunDirection[1], 0.6f) && Near(plain.sunDirection[2], -0.8f));
        CHECK(Near(plain.sunColour[0], 1.0f) && Near(plain.sunColour[1], 0.2f) && plain.sunColour[2] == 0.0f);   // red first
        CHECK(std::memcmp(plain.skyAmbient, plain.horizonAmbient, 12) == 0 && std::memcmp(plain.skyAmbient, plain.groundAmbient, 12) == 0);

        // The client shows the main ambient at half its red: the horizon's and the ground's follow.
        WXL_LightState state = {};
        state.valid = 1;
        state.ambient = {0.4f, 0.4f, 0.0f}, state.horizonAmbient = {0.6f, 0.3f, 0.1f}, state.groundAmbient = {0.2f, 0.9f, 0.0f};
        const WXL_GxBuildingLight retail = Both(light, &state);
        CHECK(Near(retail.horizonAmbient[0], 0.3f) && Near(retail.horizonAmbient[1], 0.3f) && retail.horizonAmbient[2] == 0.0f);
        CHECK(Near(retail.groundAmbient[0], 0.1f) && Near(retail.groundAmbient[1], 0.9f));

        DayLight none = light;
        none.m_dir = {};
        const WXL_GxBuildingLight dark = Both(none, &state);
        CHECK(dark.sunDirection[0] == 0.0f && dark.sunDirection[1] == 0.0f && dark.sunDirection[2] == 0.0f);
    }

    void Fog()
    {
        DayFog from = {{51, 0, 255, 0}, 100.0f, 600.0f, 1.5f};
        WXL_GxGroundFog fog;
        CHECK(wxl::FillClientFog(from, fog));
        CHECK(fog.flags == WXL_GX_GROUND_FOG_OLDER && fog.weight == 1.0f && fog.start == 100.0f && fog.end == 600.0f && fog.power == 1.5f);
        CHECK(Near(fog.nearColour[0], 1.0f) && Near(fog.farColour[2], 0.2f) && std::memcmp(fog.nearColour, fog.upperFarColour, 12) == 0);
        for (const DayFog& nothing : {DayFog{{}, 100.0f, 100.0f, 1.0f}, DayFog{{}, 100.0f, 600.0f, 0.0f}, DayFog{{}, 100.0f, INFINITY, 1.0f}})
            CHECK(!wxl::FillClientFog(nothing, fog));
    }
}

int main()
{
    Light();
    Fog();
    std::printf("%s\n", g_failures ? "place-light-check: failures" : "place-light-check: ok");
    return g_failures ? 1 : 0;
}
