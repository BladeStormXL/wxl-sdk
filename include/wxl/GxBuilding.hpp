// SPDX-License-Identifier: GPL-3.0-or-later
// GxBuilding: the wxl.gxbuilding service in C++.
//
//     static const Service<GxBuilding> service;
//     const GxBuilding* buildings = service.Get();
//     if (buildings && buildings->Available())
//     {
//         if (buildings->Session() != known) { /* tell everything again */ }
//         while (buildings->Room())  /* the nearest first */
//         {
//             /* BuildingMade before its first group and its first place, then GroupMade; stop at LATER */
//         }
//         buildings->PlaceMade(GxBuilding::Place(place, building, matrix));
//         buildings->Ready(ready);
//         WXL_GxBuildingFrame frame = GxBuilding::MakeFrame();
//         /* visible: the groups GxBuilding::IsReady(ready, group) to draw first; drawCount; glows */
//         uint32_t answer = buildings->Frame(frame);           // with the light the ground told
//         if (answer == WXL_GX_BUILDING_NO_LIGHT)
//         {
//             WXL_GxBuildingLight light = GxBuilding::Light(); /* its values */
//             frame.light = &light;
//             answer = buildings->Frame(frame);
//         }
//         /* answer OK: the first drawCount are left out of the client's draws; else the client draws everything */
//     }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/GxBuilding.h"

#include <cstdint>
#include <cstring>

namespace wxl
{
    /// The buildings of the world drawn by the renderer from files and places it is told once, which a renderer that draws the
    /// GX stream itself publishes.
    class GxBuilding
    {
    public:
        /// The bits of every group, as Ready fills them.
        struct Bits
        {
            uint32_t words[WXL_GX_BUILDING_READY_WORDS] = {};
        };

        GxBuilding() = default;
        explicit GxBuilding(const WXL_GxBuildingApi* api) : m_api(api) {}

        /// The C table.
        const WXL_GxBuildingApi* Table() const { return m_api; }

        /// True while the renderer draws the buildings in this session.
        bool Available() const { return m_api->Available() != 0; }

        /// The renderer's session: with another one than before, everything is told again.
        uint32_t Session() const { return m_api->Session(); }

        /// The bytes of buildings and groups this frame still takes, after what the ground told in it.
        uint32_t Room() const { return m_api->Room(); }

        /// WXL_GX_BUILDING_OK, or why nothing was taken (LastError() says more of an INVALID).
        uint32_t    Clear() const { return m_api->Clear(); }
        uint32_t    BuildingMade(const WXL_GxBuilding& building) const { return m_api->BuildingMade(&building); }
        uint32_t    BuildingGone(uint32_t number) const { return m_api->BuildingGone(number); }
        uint32_t    GroupMade(const WXL_GxBuildingGroup& group) const { return m_api->GroupMade(&group); }
        uint32_t    GroupGone(uint32_t number) const { return m_api->GroupGone(number); }
        uint32_t    PlaceMade(const WXL_GxBuildingPlace& place) const { return m_api->PlaceMade(&place); }
        uint32_t    PlaceGone(uint32_t number) const { return m_api->PlaceGone(number); }
        uint32_t    Frame(const WXL_GxBuildingFrame& frame) const { return m_api->Frame(&frame); }
        const char* LastError() const { return m_api->LastError(); }

        /// Every bit, those the renderer does not give 0.
        void Ready(Bits& bits) const
        {
            const uint32_t written = m_api->Ready(bits.words, WXL_GX_BUILDING_READY_WORDS);
            for (uint32_t i = written; i < WXL_GX_BUILDING_READY_WORDS; ++i)
                bits.words[i] = 0u;
        }

        static bool IsReady(const Bits& bits, uint32_t group)
        {
            return group < WXL_GX_BUILDING_MAX_GROUPS && (bits.words[group / 32u] >> (group % 32u) & 1u) != 0u;
        }

        /// A building without a material and without an ambient colour of its own; the materials are to be given.
        static WXL_GxBuilding Building(uint32_t number, uint32_t rootFlags)
        {
            WXL_GxBuilding building;
            std::memset(&building, 0, sizeof building);
            building.structSize    = sizeof building;
            building.number        = number;
            building.rootFlags     = rootFlags;
            building.materialBytes = sizeof(WXL_GxBuildingMaterial);
            building.ambientBytes  = sizeof(WXL_GxBuildingAmbient);
            return building;
        }

        /// A material without a picture, a glow or a tint.
        static WXL_GxBuildingMaterial Material(uint32_t shader, uint32_t blend, uint32_t flags)
        {
            WXL_GxBuildingMaterial material;
            std::memset(&material, 0, sizeof material);
            material.shader = shader;
            material.blend  = blend;
            material.flags  = flags;
            return material;
        }

        /// A group with nothing in it, its indices of 2 bytes; positions, normals, indices and batches, with their counts, are to be given.
        static WXL_GxBuildingGroup Group(uint32_t number, uint32_t building, uint32_t flags)
        {
            WXL_GxBuildingGroup group;
            std::memset(&group, 0, sizeof group);
            group.structSize = sizeof group;
            group.number     = number;
            group.building   = building;
            group.flags      = flags;
            group.indexBytes = 2;
            group.batchBytes = sizeof(WXL_GxBuildingBatch);
            return group;
        }

        /// A place whose matrix is @p matrix (16 numbers, by rows as the client keeps it).
        static WXL_GxBuildingPlace Place(uint32_t number, uint32_t building, const float* matrix, uint32_t doodadSet = 0)
        {
            WXL_GxBuildingPlace place;
            std::memset(&place, 0, sizeof place);
            place.structSize = sizeof place;
            place.number     = number;
            place.building   = building;
            place.doodadSet  = doodadSet;
            std::memcpy(place.matrix, matrix, sizeof place.matrix);
            return place;
        }

        /// No sun, no fog, the ambient light black.
        static WXL_GxBuildingLight Light()
        {
            WXL_GxBuildingLight light;
            std::memset(&light, 0, sizeof light);
            light.fogBytes = sizeof(WXL_GxGroundFog);
            return light;
        }

        /// A frame without a group, its light the one last told in it, that of the windows black.
        static WXL_GxBuildingFrame MakeFrame()
        {
            WXL_GxBuildingFrame frame;
            std::memset(&frame, 0, sizeof frame);
            frame.structSize   = sizeof frame;
            frame.lightBytes   = sizeof(WXL_GxBuildingLight);
            frame.visibleBytes = sizeof(WXL_GxBuildingVisible);
            frame.glowBytes    = sizeof(WXL_GxBuildingGlow);
            return frame;
        }

    private:
        const WXL_GxBuildingApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::GxBuilding>
{
    using Table                           = WXL_GxBuildingApi;
    static constexpr const char* kName    = WXL_GX_BUILDING_API_NAME;
    static constexpr uint32_t    kVersion = WXL_GX_BUILDING_API_VERSION;
};
