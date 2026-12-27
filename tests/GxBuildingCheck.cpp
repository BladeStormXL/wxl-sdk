// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-gx-building-check.exe: the wxl.gxbuilding structures as a caller and a renderer built apart must see them (the place of
// every member), and the C++ wrapper over a table made up here: what it fills in, what it passes on, the ready bits.

#include "wxl/GxBuilding.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using wxl::GxBuilding;

    constexpr size_t At(size_t x86, size_t x64) { return sizeof(void*) == 4 ? x86 : x64; }

#define PLACED(type, member, x86, x64) static_assert(offsetof(type, member) == At(x86, x64))
    PLACED(WXL_GxBuildingMaterial, flags, 8, 8);
    PLACED(WXL_GxBuildingMaterial, glow, 12, 12);
    PLACED(WXL_GxBuildingMaterial, tint, 16, 16);
    PLACED(WXL_GxBuildingMaterial, pictures, 20, 24);
    PLACED(WXL_GxBuildingAmbient, colour, 4, 4);
    PLACED(WXL_GxBuilding, rootFlags, 8, 8);
    PLACED(WXL_GxBuilding, headerAmbient, 12, 12);
    PLACED(WXL_GxBuilding, materialCount, 16, 16);
    PLACED(WXL_GxBuilding, ambientCount, 24, 24);
    PLACED(WXL_GxBuilding, materials, 32, 32);
    PLACED(WXL_GxBuilding, ambients, 36, 40);
    PLACED(WXL_GxBuilding, volumeAmbient, 40, 48);
    PLACED(WXL_GxBuildingBatch, material, 8, 8);
    PLACED(WXL_GxBuildingBatch, flags, 12, 12);
    PLACED(WXL_GxBuildingGroup, building, 8, 8);
    PLACED(WXL_GxBuildingGroup, doorBatches, 16, 16);
    PLACED(WXL_GxBuildingGroup, vertexCount, 28, 28);
    PLACED(WXL_GxBuildingGroup, indexBytes, 36, 36);
    PLACED(WXL_GxBuildingGroup, batchBytes, 44, 44);
    PLACED(WXL_GxBuildingGroup, coordinateCount, 52, 52);
    PLACED(WXL_GxBuildingGroup, positions, 56, 56);
    PLACED(WXL_GxBuildingGroup, colours, 64, 72);
    PLACED(WXL_GxBuildingGroup, coordinates, 72, 88);
    PLACED(WXL_GxBuildingGroup, weights, 88, 120);
    PLACED(WXL_GxBuildingGroup, ambient, 92, 128);
    PLACED(WXL_GxBuildingGroup, indices, 96, 136);
    PLACED(WXL_GxBuildingGroup, batches, 100, 144);
    PLACED(WXL_GxBuildingPlace, doodadSet, 12, 12);
    PLACED(WXL_GxBuildingPlace, matrix, 16, 16);
    PLACED(WXL_GxBuildingLight, groundAmbient, 48, 48);
    PLACED(WXL_GxBuildingLight, fogCount, 60, 60);
    PLACED(WXL_GxBuildingLight, fogs, 68, 72);
    PLACED(WXL_GxBuildingVisible, marks, 8, 8);
    PLACED(WXL_GxBuildingGlow, colour, 8, 8);
    PLACED(WXL_GxBuildingFrame, windowSunColour, 8, 8);
    PLACED(WXL_GxBuildingFrame, lightBytes, 32, 32);
    PLACED(WXL_GxBuildingFrame, visibleCount, 40, 40);
    PLACED(WXL_GxBuildingFrame, glowCount, 56, 56);
    PLACED(WXL_GxBuildingFrame, light, 60, 64);
    PLACED(WXL_GxBuildingFrame, glows, 68, 80);
    PLACED(WXL_GxBuildingApi, Session, 12, 16);
    PLACED(WXL_GxBuildingApi, Room, 44, 80);
    PLACED(WXL_GxBuildingApi, LastError, 56, 104);
#undef PLACED

    static_assert(WXL_GX_BUILDING_READY_WORDS * 32u == WXL_GX_BUILDING_MAX_GROUPS);
    // The two services give the same answers the same numbers, and one light has the same rules in both.
    static_assert(WXL_GX_BUILDING_OK == WXL_GX_GROUND_OK && WXL_GX_BUILDING_UNAVAILABLE == WXL_GX_GROUND_UNAVAILABLE &&
                  WXL_GX_BUILDING_WRONG_THREAD == WXL_GX_GROUND_WRONG_THREAD && WXL_GX_BUILDING_NOT_IN_FRAME == WXL_GX_GROUND_NOT_IN_FRAME &&
                  WXL_GX_BUILDING_INVALID == WXL_GX_GROUND_INVALID && WXL_GX_BUILDING_LATER == WXL_GX_GROUND_LATER);
    static_assert(offsetof(WXL_GxBuildingLight, fogCount) == offsetof(WXL_GxGroundFrame, fogCount) - offsetof(WXL_GxGroundFrame, sunDirection));

    // A renderer of nothing: it keeps what it was given.
    uint32_t            g_words = 2;
    uint32_t            g_gone[3] = { ~0u, ~0u, ~0u };
    uint32_t            g_clears = 0;
    WXL_GxBuilding      g_building;
    WXL_GxBuildingGroup g_group;
    WXL_GxBuildingPlace g_place;
    WXL_GxBuildingFrame g_frame;

    uint32_t __cdecl    Available() { return 1u; }
    uint32_t __cdecl    Session() { return 7u; }
    uint32_t __cdecl    Clear() { return ++g_clears, WXL_GX_BUILDING_OK; }
    uint32_t __cdecl    BuildingMade(const WXL_GxBuilding* building) { return g_building = *building, WXL_GX_BUILDING_LATER; }
    uint32_t __cdecl    BuildingGone(uint32_t number) { return g_gone[0] = number, WXL_GX_BUILDING_OK; }
    uint32_t __cdecl    GroupMade(const WXL_GxBuildingGroup* group) { return g_group = *group, WXL_GX_BUILDING_INVALID; }
    uint32_t __cdecl    GroupGone(uint32_t number) { return g_gone[1] = number, WXL_GX_BUILDING_OK; }
    uint32_t __cdecl    PlaceMade(const WXL_GxBuildingPlace* place) { return g_place = *place, WXL_GX_BUILDING_OK; }
    uint32_t __cdecl    PlaceGone(uint32_t number) { return g_gone[2] = number, WXL_GX_BUILDING_OK; }
    uint32_t __cdecl    Room() { return 99u; }
    uint32_t __cdecl    Frame(const WXL_GxBuildingFrame* frame) { return g_frame = *frame, WXL_GX_BUILDING_NO_LIGHT; }
    const char* __cdecl LastError() { return "why"; }
    uint32_t __cdecl    Ready(uint32_t* bits, uint32_t count)
    {
        for (uint32_t i = 0; i < g_words && i < count; ++i)
            bits[i] = 0x80000001u;
        return g_words;
    }

    const WXL_GxBuildingApi g_table = { sizeof g_table, WXL_GX_BUILDING_API_VERSION, Available, Session, Clear, BuildingMade, BuildingGone,
                                        GroupMade, GroupGone, PlaceMade, PlaceGone, Room, Frame, Ready, LastError };

    void Wrapper()
    {
        const GxBuilding buildings(&g_table);
        CHECK(buildings.Available() && buildings.Session() == 7u && buildings.Room() == 99u && buildings.Table() == &g_table);

        CHECK(buildings.BuildingMade(GxBuilding::Building(3u, 0x0Au)) == WXL_GX_BUILDING_LATER);
        CHECK(g_building.structSize == sizeof g_building && g_building.number == 3u && g_building.rootFlags == 0x0Au);
        CHECK(g_building.materialBytes == sizeof(WXL_GxBuildingMaterial) && g_building.ambientBytes == sizeof(WXL_GxBuildingAmbient));
        CHECK(!g_building.materials && !g_building.ambients && !g_building.volumeAmbient && !g_building.materialCount);

        CHECK(buildings.GroupMade(GxBuilding::Group(8191u, 3u, 0x48u)) == WXL_GX_BUILDING_INVALID && std::strcmp(buildings.LastError(), "why") == 0);
        CHECK(g_group.structSize == sizeof g_group && g_group.number == 8191u && g_group.building == 3u && g_group.flags == 0x48u);
        CHECK(g_group.indexBytes == 2u && !g_group.colourCount && !g_group.coordinateCount);
        CHECK(g_group.batchBytes == sizeof(WXL_GxBuildingBatch) && !g_group.colours[0] && !g_group.coordinates[3] && !g_group.ambient);

        float matrix[16];
        for (int i = 0; i < 16; ++i)
            matrix[i] = static_cast<float>(i);
        CHECK(buildings.PlaceMade(GxBuilding::Place(5u, 3u, matrix, 2u)) == WXL_GX_BUILDING_OK);
        CHECK(g_place.structSize == sizeof g_place && g_place.number == 5u && g_place.building == 3u && g_place.doodadSet == 2u);
        CHECK(g_place.matrix[0] == 0.0f && g_place.matrix[12] == 12.0f && g_place.matrix[15] == 15.0f);

        CHECK(buildings.BuildingGone(1u) == WXL_GX_BUILDING_OK && buildings.GroupGone(2u) == WXL_GX_BUILDING_OK && buildings.PlaceGone(4u) == WXL_GX_BUILDING_OK);
        CHECK(g_gone[0] == 1u && g_gone[1] == 2u && g_gone[2] == 4u);
        CHECK(buildings.Clear() == WXL_GX_BUILDING_OK && g_clears == 1u);

        CHECK(buildings.Frame(GxBuilding::MakeFrame()) == WXL_GX_BUILDING_NO_LIGHT);
        CHECK(g_frame.structSize == sizeof g_frame && g_frame.lightBytes == sizeof(WXL_GxBuildingLight) && !g_frame.light);
        CHECK(g_frame.visibleBytes == sizeof(WXL_GxBuildingVisible) && g_frame.glowBytes == sizeof(WXL_GxBuildingGlow));
        CHECK(!g_frame.visible && !g_frame.glows && g_frame.visibleCount == 0u && g_frame.glowCount == 0u);

        const WXL_GxBuildingMaterial material = GxBuilding::Material(23u, 1u, 0x14u);
        CHECK(material.shader == 23u && material.blend == 1u && material.flags == 0x14u && !material.pictures[0] && !material.pictures[8]);
        CHECK(material.glow[0] == 0u && material.tint[3] == 0u);
        const WXL_GxBuildingLight light = GxBuilding::Light();
        CHECK(light.fogBytes == sizeof(WXL_GxGroundFog) && light.fogCount == 0u && !light.fogs && light.sunDirection[2] == 0.0f);
    }

    void ReadyBits()
    {
        const GxBuilding buildings(&g_table);
        GxBuilding::Bits bits;
        std::memset(&bits, 0xFF, sizeof bits);
        buildings.Ready(bits);   // what the renderer does not give reads 0
        CHECK(GxBuilding::IsReady(bits, 0u) && GxBuilding::IsReady(bits, 31u) && GxBuilding::IsReady(bits, 32u) && GxBuilding::IsReady(bits, 63u));
        CHECK(!GxBuilding::IsReady(bits, 1u) && !GxBuilding::IsReady(bits, 64u) && !GxBuilding::IsReady(bits, WXL_GX_BUILDING_MAX_GROUPS - 1u));
        CHECK(!GxBuilding::IsReady(bits, WXL_GX_BUILDING_MAX_GROUPS));
        g_words = 0u;
        buildings.Ready(bits);
        CHECK(!GxBuilding::IsReady(bits, 0u));
    }
}

int main()
{
    Wrapper();
    ReadyBits();
    std::printf("%s\n", g_failures ? "gx-building-check: failures" : "gx-building-check: ok");
    return g_failures ? 1 : 0;
}
