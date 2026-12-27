// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-gx-lamps-check.exe: the wxl.gxlamps structures as a caller and a renderer built apart must see them (the place of every
// member), and the C++ wrapper over a table made up here: what it fills in, what it passes on.

#include "wxl/GxBuilding.hpp"
#include "wxl/GxLamps.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using wxl::GxLamps;

#define PLACED(type, member, x86, x64) static_assert(offsetof(type, member) == (sizeof(void*) == 4 ? (x86) : (x64)))
    PLACED(WXL_GxLamp, place, 4, 4);
    PLACED(WXL_GxLamp, colour, 16, 16);
    PLACED(WXL_GxLamp, start, 28, 28);
    PLACED(WXL_GxLamp, end, 32, 32);
    PLACED(WXL_GxLamp, direction, 36, 36);
    PLACED(WXL_GxLamp, innerAngle, 48, 48);
    PLACED(WXL_GxLamp, outerAngle, 52, 52);
    PLACED(WXL_GxLamp, edgePower, 56, 56);
    PLACED(WXL_GxLamp, bearerPlace, 60, 60);
    PLACED(WXL_GxLamp, bearerReach, 72, 72);
    PLACED(WXL_GxLampsApi, Available, 8, 8);
    PLACED(WXL_GxLampsApi, Session, 12, 16);
    PLACED(WXL_GxLampsApi, Tell, 16, 24);
    PLACED(WXL_GxLampsApi, LastError, 20, 32);
#undef PLACED

    // The services give the same answers the same numbers.
    static_assert(WXL_GX_LAMPS_OK == WXL_GX_BUILDING_OK && WXL_GX_LAMPS_UNAVAILABLE == WXL_GX_BUILDING_UNAVAILABLE &&
                  WXL_GX_LAMPS_WRONG_THREAD == WXL_GX_BUILDING_WRONG_THREAD && WXL_GX_LAMPS_NOT_IN_FRAME == WXL_GX_BUILDING_NOT_IN_FRAME &&
                  WXL_GX_LAMPS_INVALID == WXL_GX_BUILDING_INVALID && WXL_GX_LAMPS_LATER == WXL_GX_BUILDING_LATER);
    static_assert(WXL_GX_LAMPS_SOURCE_CHARACTER < WXL_GX_LAMPS_MAX_SOURCES);

    // A renderer of nothing: it keeps what it was given.
    struct Told
    {
        uint32_t          source, lampBytes, count;
        const WXL_GxLamp* lamps;
    } g_told;

    uint32_t __cdecl    Available() { return 1u; }
    uint32_t __cdecl    Session() { return 7u; }
    const char* __cdecl LastError() { return "why"; }
    uint32_t __cdecl    Tell(uint32_t source, const WXL_GxLamp* lamps, uint32_t lampBytes, uint32_t count)
    {
        g_told = { source, lampBytes, count, lamps };
        return count ? WXL_GX_LAMPS_LATER : WXL_GX_LAMPS_OK;
    }

    const WXL_GxLampsApi g_table = { sizeof g_table, WXL_GX_LAMPS_API_VERSION, Available, Session, Tell, LastError };

    bool Same(const float* a, const float* b) { return std::memcmp(a, b, 12) == 0; }
}

int main()
{
    const GxLamps lamps(&g_table);
    CHECK(lamps.Available() && lamps.Session() == 7u && lamps.Table() == &g_table && std::strcmp(lamps.LastError(), "why") == 0);

    const float place[3] = { 1.0f, 2.0f, 3.0f }, colour[3] = { 4.0f, 0.5f, 0.0f }, down[3] = { 0.0f, 0.0f, -1.0f }, feet[3] = { 7.0f, 8.0f, 9.0f };
    const float none[3]  = {};
    const WXL_GxLamp two[2] = { GxLamps::CarriedBy(GxLamps::Lamp(place, colour, 3.0f, 9.0f), feet, 1.5f),
                                GxLamps::Cone(place, colour, 5.0f, 20.0f, down, 0.25f, 0.5f, 2.0f) };
    CHECK(two[0].flags == 0u && Same(two[0].place, place) && Same(two[0].colour, colour) && two[0].start == 3.0f && two[0].end == 9.0f);
    CHECK(Same(two[0].direction, none) && !two[0].innerAngle && !two[0].outerAngle && !two[0].edgePower);
    CHECK(Same(two[0].bearerPlace, feet) && two[0].bearerReach == 1.5f);
    CHECK(two[1].flags == WXL_GX_LAMP_CONE && two[1].start == 5.0f && two[1].end == 20.0f && Same(two[1].direction, down));
    CHECK(two[1].innerAngle == 0.25f && two[1].outerAngle == 0.5f && two[1].edgePower == 2.0f && two[1].bearerReach == 0.0f);

    CHECK(lamps.Tell(WXL_GX_LAMPS_SOURCE_BUILDINGS, two, 2) == WXL_GX_LAMPS_LATER);
    CHECK(g_told.source == WXL_GX_LAMPS_SOURCE_BUILDINGS && g_told.lampBytes == sizeof(WXL_GxLamp) && g_told.count == 2u && g_told.lamps == two);
    CHECK(lamps.None(WXL_GX_LAMPS_SOURCE_MAP) == WXL_GX_LAMPS_OK && g_told.source == WXL_GX_LAMPS_SOURCE_MAP && !g_told.count && !g_told.lamps);

    std::printf("%s\n", g_failures ? "gx-lamps-check: failures" : "gx-lamps-check: ok");
    return g_failures ? 1 : 0;
}
