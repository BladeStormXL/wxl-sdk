// SPDX-License-Identifier: GPL-3.0-or-later
// GxGround: the wxl.gxground service in C++.
//
//     static const Service<GxGround> service;
//     const GxGround* ground = service.Get();
//     if (ground && ground->Available())
//     {
//         if (ground->Session() != known) { /* tell every chunk again */ }
//         WXL_GxGroundChunk chunk = GxGround::Chunk(number, row, column);
//         /* heights, normals, layers */
//         ground->ChunkMade(chunk);
//         ground->Ready(ready);
//         WXL_GxGroundFrame frame = GxGround::MakeFrame();
//         /* light, fogs, visible: those GxGround::IsReady(ready, number) first */
//         ground->Frame(frame);
//     }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/GxGround.h"

#include <cstdint>
#include <cstring>

namespace wxl
{
    /// The ground of the world drawn by the renderer from chunks it is told once, which a renderer that draws the GX stream
    /// itself publishes.
    class GxGround
    {
    public:
        /// The bits of every number, as Ready fills them.
        struct Bits
        {
            uint32_t words[WXL_GX_GROUND_READY_WORDS] = {};
        };

        GxGround() = default;
        explicit GxGround(const WXL_GxGroundApi* api) : m_api(api) {}

        /// The C table.
        const WXL_GxGroundApi* Table() const { return m_api; }

        /// True while the renderer draws the ground in this session.
        bool Available() const { return m_api->Available() != 0; }

        /// The renderer's session: with another one than before, every chunk is told again.
        uint32_t Session() const { return m_api->Session(); }

        /// WXL_GX_GROUND_OK, or why nothing was taken (LastError() says more of an INVALID).
        uint32_t    Clear() const { return m_api->Clear(); }
        uint32_t    ChunkMade(const WXL_GxGroundChunk& chunk) const { return m_api->ChunkMade(&chunk); }
        uint32_t    ChunkGone(uint32_t number) const { return m_api->ChunkGone(number); }
        uint32_t    Frame(const WXL_GxGroundFrame& frame) const { return m_api->Frame(&frame); }
        const char* LastError() const { return m_api->LastError(); }

        /// Every bit, those the renderer does not give 0.
        void Ready(Bits& bits) const
        {
            const uint32_t written = m_api->Ready(bits.words, WXL_GX_GROUND_READY_WORDS);
            for (uint32_t i = written; i < WXL_GX_GROUND_READY_WORDS; ++i)
                bits.words[i] = 0u;
        }

        static bool IsReady(const Bits& bits, uint32_t number)
        {
            return number < WXL_GX_GROUND_MAX_CHUNKS && (bits.words[number / 32u] >> (number % 32u) & 1u) != 0u;
        }

        /// A chunk at its place with nothing in it: no hole, no colour, no shadow; heights, normals and layers are to be given.
        static WXL_GxGroundChunk Chunk(uint32_t number, uint32_t row, uint32_t column)
        {
            WXL_GxGroundChunk chunk;
            std::memset(&chunk, 0, sizeof chunk);
            chunk.structSize = sizeof chunk;
            chunk.number     = number;
            chunk.row        = row;
            chunk.column     = column;
            chunk.weightSide = 64u;
            chunk.layerBytes = sizeof(WXL_GxGroundLayer);
            return chunk;
        }

        /// An ordinary layer that lies still, without weights and without a height.
        static WXL_GxGroundLayer Layer(const char* colour)
        {
            WXL_GxGroundLayer layer;
            std::memset(&layer, 0, sizeof layer);
            layer.colour       = colour;
            layer.repeats      = 8.0f;
            layer.heightOffset = 1.0f;
            return layer;
        }

        /// A fog that hides nothing, with a whole share.
        static WXL_GxGroundFog Fog()
        {
            WXL_GxGroundFog fog;
            std::memset(&fog, 0, sizeof fog);
            fog.weight         = 1.0f;
            fog.end            = 1000000.0f;
            fog.power          = 1.0f;
            fog.planeCurve[2]  = 1.0f;
            fog.colourDistance = 1.0f;
            fog.endFar         = 1.0f;
            fog.endShare       = 1.0f;
            return fog;
        }

        /// A frame without a sun, a fog or a chunk, its ambient light black.
        static WXL_GxGroundFrame MakeFrame()
        {
            WXL_GxGroundFrame frame;
            std::memset(&frame, 0, sizeof frame);
            frame.structSize = sizeof frame;
            frame.fogBytes   = sizeof(WXL_GxGroundFog);
            return frame;
        }

    private:
        const WXL_GxGroundApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::GxGround>
{
    using Table                           = WXL_GxGroundApi;
    static constexpr const char* kName    = WXL_GX_GROUND_API_NAME;
    static constexpr uint32_t    kVersion = WXL_GX_GROUND_API_VERSION;
};
