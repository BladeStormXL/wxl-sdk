// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-gx-ground-check.exe: the wxl.gxground structures as a caller and a renderer built apart must see them (the place of
// every member), and the C++ wrapper over a table made up here: what it fills in, what it passes on, the ready bits.

#include "wxl/GxGround.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using wxl::GxGround;

    constexpr size_t At(size_t x86, size_t x64) { return sizeof(void*) == 4 ? x86 : x64; }

#define PLACED(type, member, x86, x64) static_assert(offsetof(type, member) == At(x86, x64))
    PLACED(WXL_GxGroundLayer, weights, 8, 16);
    PLACED(WXL_GxGroundLayer, weightBytes, 12, 24);
    PLACED(WXL_GxGroundLayer, repeats, 24, 36);
    PLACED(WXL_GxGroundLayer, move, 36, 48);
    PLACED(WXL_GxGroundChunk, row, 8, 8);
    PLACED(WXL_GxGroundChunk, mix, 16, 16);
    PLACED(WXL_GxGroundChunk, layerCount, 28, 28);
    PLACED(WXL_GxGroundChunk, holes, 36, 36);
    PLACED(WXL_GxGroundChunk, layerBytes, 44, 44);
    PLACED(WXL_GxGroundChunk, heights, 48, 48);
    PLACED(WXL_GxGroundChunk, layers, 64, 80);
    PLACED(WXL_GxGroundFog, planeCurve, 40, 40);
    PLACED(WXL_GxGroundFog, nearColour, 60, 60);
    PLACED(WXL_GxGroundFog, sunColour, 116, 116);
    PLACED(WXL_GxGroundFog, endCurve, 148, 148);
    PLACED(WXL_GxGroundFrame, sunDirection, 8, 8);
    PLACED(WXL_GxGroundFrame, skyAmbient, 32, 32);
    PLACED(WXL_GxGroundFrame, fogCount, 68, 68);
    PLACED(WXL_GxGroundFrame, visibleCount, 76, 76);
    PLACED(WXL_GxGroundFrame, fogs, 88, 88);
    PLACED(WXL_GxGroundFrame, visible, 92, 96);
    PLACED(WXL_GxGroundApi, Session, 12, 16);
    PLACED(WXL_GxGroundApi, LastError, 36, 64);
#undef PLACED

    static_assert(WXL_GX_GROUND_READY_WORDS * 32u == WXL_GX_GROUND_MAX_CHUNKS);
    static_assert(WXL_GX_GROUND_VERTICES == 9u * 9u + 8u * 8u);

    // A renderer of nothing: it keeps what it was given.
    uint32_t          g_words = 2;
    uint32_t          g_gone  = ~0u;
    uint32_t          g_clears = 0;
    WXL_GxGroundChunk g_chunk;
    WXL_GxGroundFrame g_frame;

    uint32_t __cdecl    Available() { return 1u; }
    uint32_t __cdecl    Session() { return 7u; }
    uint32_t __cdecl    Clear() { return ++g_clears, WXL_GX_GROUND_OK; }
    uint32_t __cdecl    Made(const WXL_GxGroundChunk* chunk) { return g_chunk = *chunk, WXL_GX_GROUND_LATER; }
    uint32_t __cdecl    Gone(uint32_t number) { return g_gone = number, WXL_GX_GROUND_OK; }
    uint32_t __cdecl    Frame(const WXL_GxGroundFrame* frame) { return g_frame = *frame, WXL_GX_GROUND_INVALID; }
    const char* __cdecl LastError() { return "why"; }
    uint32_t __cdecl    Ready(uint32_t* bits, uint32_t count)
    {
        for (uint32_t i = 0; i < g_words && i < count; ++i)
            bits[i] = 0x80000001u;
        return g_words;
    }

    void Wrapper()
    {
        const WXL_GxGroundApi table = { sizeof table, WXL_GX_GROUND_API_VERSION, Available, Session, Clear, Made, Gone, Frame,
                                        Ready, LastError };
        const GxGround        ground(&table);
        CHECK(ground.Available() && ground.Session() == 7u && ground.Table() == &table);

        CHECK(ground.ChunkMade(GxGround::Chunk(3u, 1023u, 5u)) == WXL_GX_GROUND_LATER);
        CHECK(g_chunk.structSize == sizeof g_chunk && g_chunk.number == 3u && g_chunk.row == 1023u && g_chunk.column == 5u);
        CHECK(g_chunk.weightSide == 64u && g_chunk.layerBytes == sizeof(WXL_GxGroundLayer) && !g_chunk.colours && !g_chunk.bakedShadow);
        CHECK(ground.ChunkGone(9u) == WXL_GX_GROUND_OK && g_gone == 9u);
        CHECK(ground.Clear() == WXL_GX_GROUND_OK && g_clears == 1u);
        CHECK(ground.Frame(GxGround::MakeFrame()) == WXL_GX_GROUND_INVALID && std::strcmp(ground.LastError(), "why") == 0);
        CHECK(g_frame.structSize == sizeof g_frame && g_frame.fogBytes == sizeof(WXL_GxGroundFog) && g_frame.fogCount == 0u);
        CHECK(!g_frame.fogs && !g_frame.visible && g_frame.visibleCount == 0u);

        const WXL_GxGroundLayer layer = GxGround::Layer("a.blp");
        CHECK(layer.repeats == 8.0f && layer.heightScale == 0.0f && layer.heightOffset == 1.0f && layer.flags == 0u);
        CHECK(layer.weightForm == WXL_GX_GROUND_WEIGHTS_NONE && !layer.weights && !layer.height && layer.move[0] == 0.0f);
        const WXL_GxGroundFog fog = GxGround::Fog();
        CHECK(fog.density == 0.0f && fog.end == 1000000.0f && fog.planeCurve[2] == 1.0f && fog.endShare == 1.0f && fog.endFar != fog.endNear);
    }

    void ReadyBits()
    {
        const WXL_GxGroundApi table = { sizeof table, WXL_GX_GROUND_API_VERSION, Available, Session, Clear, Made, Gone, Frame,
                                        Ready, LastError };
        const GxGround        ground(&table);
        GxGround::Bits        bits;
        std::memset(&bits, 0xFF, sizeof bits);
        ground.Ready(bits);   // what the renderer does not give reads 0
        CHECK(GxGround::IsReady(bits, 0u) && GxGround::IsReady(bits, 31u) && GxGround::IsReady(bits, 32u) && GxGround::IsReady(bits, 63u));
        CHECK(!GxGround::IsReady(bits, 1u) && !GxGround::IsReady(bits, 64u) && !GxGround::IsReady(bits, WXL_GX_GROUND_MAX_CHUNKS - 1u));
        CHECK(!GxGround::IsReady(bits, WXL_GX_GROUND_MAX_CHUNKS));
        g_words = 0u;
        ground.Ready(bits);
        CHECK(!GxGround::IsReady(bits, 0u));
    }
}

int main()
{
    Wrapper();
    ReadyBits();
    std::printf("%s\n", g_failures ? "gx-ground-check: failures" : "gx-ground-check: ok");
    return g_failures ? 1 : 0;
}
