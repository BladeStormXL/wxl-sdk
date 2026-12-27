// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-gx-model-check.exe: the wxl.gxmodel structures as a caller and a renderer built apart must see them (the place of every
// member), and the C++ wrapper over a table made up here: what it fills in, what it passes on, the ready bits.

#include "wxl/GxModel.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using wxl::GxModel;

    constexpr size_t At(size_t x86, size_t x64) { return sizeof(void*) == 4 ? x86 : x64; }

#define PLACED(type, member, x86, x64) static_assert(offsetof(type, member) == At(x86, x64))
    PLACED(WXL_GxModel, number, 4, 4);
    PLACED(WXL_GxModel, levelCount, 8, 8);
    PLACED(WXL_GxModel, textureCount, 12, 12);
    PLACED(WXL_GxModel, boneCount, 16, 16);
    PLACED(WXL_GxModel, sectionCount, 20, 20);
    PLACED(WXL_GxModel, batchCount, 24, 24);
    PLACED(WXL_GxModel, colourCount, 28, 28);
    PLACED(WXL_GxModel, weightCount, 32, 32);
    PLACED(WXL_GxModel, moveCount, 36, 36);
    PLACED(WXL_GxModel, path, 40, 40);
    PLACED(WXL_GxModel, skins, 44, 48);
    PLACED(WXL_GxModel, textures, 48, 56);
    PLACED(WXL_GxModelTexture, path, 4, 8);
    PLACED(WXL_GxModelTexture, texture, 8, 16);
    PLACED(WXL_GxModelInstance, model, 8, 8);
    PLACED(WXL_GxModelInstance, flags, 12, 12);
    PLACED(WXL_GxModelInstance, sectionCount, 16, 16);
    PLACED(WXL_GxModelInstance, textureCount, 20, 20);
    PLACED(WXL_GxModelInstance, textureBytes, 24, 24);
    PLACED(WXL_GxModelInstance, matrix, 28, 28);
    PLACED(WXL_GxModelInstance, sections, 92, 96);
    PLACED(WXL_GxModelInstance, textures, 96, 104);
    PLACED(WXL_GxModelLight, sunColour, 12, 12);
    PLACED(WXL_GxModelLight, ambient, 24, 24);
    PLACED(WXL_GxModelVisible, level, 4, 4);
    PLACED(WXL_GxModelVisible, flags, 8, 8);
    PLACED(WXL_GxModelVisible, opacity, 12, 12);
    PLACED(WXL_GxModelVisible, light, 16, 16);
    PLACED(WXL_GxModelVisible, boneCount, 20, 20);
    PLACED(WXL_GxModelVisible, bones, 24, 24);
    PLACED(WXL_GxModelValue, kind, 4, 4);
    PLACED(WXL_GxModelValue, index, 8, 8);
    PLACED(WXL_GxModelValue, value, 12, 12);
    PLACED(WXL_GxModelFrame, flags, 4, 4);
    PLACED(WXL_GxModelFrame, lightBytes, 8, 8);
    PLACED(WXL_GxModelFrame, fogBytes, 12, 12);
    PLACED(WXL_GxModelFrame, lateFogCount, 16, 16);
    PLACED(WXL_GxModelFrame, roomBytes, 20, 20);
    PLACED(WXL_GxModelFrame, roomCount, 24, 24);
    PLACED(WXL_GxModelFrame, visibleBytes, 28, 28);
    PLACED(WXL_GxModelFrame, visibleCount, 32, 32);
    PLACED(WXL_GxModelFrame, drawCount, 36, 36);
    PLACED(WXL_GxModelFrame, untoldCount, 40, 40);
    PLACED(WXL_GxModelFrame, valueBytes, 44, 44);
    PLACED(WXL_GxModelFrame, valueCount, 48, 48);
    PLACED(WXL_GxModelFrame, light, 52, 56);
    PLACED(WXL_GxModelFrame, lateFogs, 56, 64);
    PLACED(WXL_GxModelFrame, rooms, 60, 72);
    PLACED(WXL_GxModelFrame, visible, 64, 80);
    PLACED(WXL_GxModelFrame, values, 68, 88);
    PLACED(WXL_GxModelApi, Available, 8, 8);
    PLACED(WXL_GxModelApi, Session, 12, 16);
    PLACED(WXL_GxModelApi, Room, 36, 64);
    PLACED(WXL_GxModelApi, Frame, 40, 72);
    PLACED(WXL_GxModelApi, Here, 44, 80);
    PLACED(WXL_GxModelApi, LastError, 52, 96);
#undef PLACED

    static_assert(WXL_GX_MODEL_READY_WORDS * 32u == WXL_GX_MODEL_MAX_MODELS);
    // The services give the same answers the same numbers, and share the bytes of a frame.
    static_assert(WXL_GX_MODEL_OK == WXL_GX_BUILDING_OK && WXL_GX_MODEL_UNAVAILABLE == WXL_GX_BUILDING_UNAVAILABLE &&
                  WXL_GX_MODEL_WRONG_THREAD == WXL_GX_BUILDING_WRONG_THREAD && WXL_GX_MODEL_NOT_IN_FRAME == WXL_GX_BUILDING_NOT_IN_FRAME &&
                  WXL_GX_MODEL_INVALID == WXL_GX_BUILDING_INVALID && WXL_GX_MODEL_LATER == WXL_GX_BUILDING_LATER &&
                  WXL_GX_MODEL_NO_LIGHT == WXL_GX_BUILDING_NO_LIGHT);
    static_assert(WXL_GX_MODEL_FRAME_BYTES == WXL_GX_BUILDING_FRAME_BYTES);

    // A renderer of nothing: it keeps what it was given.
    uint32_t            g_words = 2;
    uint32_t            g_gone[2] = { ~0u, ~0u };
    uint32_t            g_clears = 0;
    WXL_GxModel         g_model;
    WXL_GxModelInstance g_instance;
    WXL_GxModelFrame    g_frame;

    uint32_t __cdecl    Available() { return 1u; }
    uint32_t __cdecl    Session() { return 7u; }
    uint32_t __cdecl    Clear() { return ++g_clears, WXL_GX_MODEL_OK; }
    uint32_t __cdecl    ModelMade(const WXL_GxModel* model) { return g_model = *model, WXL_GX_MODEL_LATER; }
    uint32_t __cdecl    ModelGone(uint32_t number) { return g_gone[0] = number, WXL_GX_MODEL_OK; }
    uint32_t __cdecl    InstanceMade(const WXL_GxModelInstance* instance) { return g_instance = *instance, WXL_GX_MODEL_INVALID; }
    uint32_t __cdecl    InstanceGone(uint32_t number) { return g_gone[1] = number, WXL_GX_MODEL_OK; }
    uint32_t __cdecl    Room() { return 99u; }
    uint32_t __cdecl    Frame(const WXL_GxModelFrame* frame, uint32_t* drawn) { return g_frame = *frame, *drawn = 5u, WXL_GX_MODEL_NO_LIGHT; }
    uint32_t __cdecl    Here() { return WXL_GX_MODEL_LATER; }
    const char* __cdecl LastError() { return "why"; }
    uint32_t __cdecl    Ready(uint32_t* bits, uint32_t count)
    {
        for (uint32_t i = 0; i < g_words && i < count; ++i)
            bits[i] = 0x80000001u;
        return g_words;
    }

    const WXL_GxModelApi g_table = { sizeof g_table, WXL_GX_MODEL_API_VERSION, Available, Session, Clear, ModelMade, ModelGone,
                                     InstanceMade, InstanceGone, Room, Frame, Here, Ready, LastError };

    void Wrapper()
    {
        const GxModel models(&g_table);
        CHECK(models.Available() && models.Session() == 7u && models.Room() == 99u && models.Table() == &g_table);

        const char* const path = "World\\crate.m2";
        CHECK(models.ModelMade(GxModel::Model(3u, path)) == WXL_GX_MODEL_LATER);
        CHECK(g_model.structSize == sizeof g_model && g_model.number == 3u && g_model.path == path);
        CHECK(!g_model.levelCount && !g_model.textureCount && !g_model.boneCount && !g_model.moveCount && !g_model.skins && !g_model.textures);

        CHECK(models.InstanceMade(GxModel::Instance(32767u, 3u, WXL_GX_MODEL_INSTANCE_ATTACHED)) == WXL_GX_MODEL_INVALID);
        CHECK(std::strcmp(models.LastError(), "why") == 0);
        CHECK(g_instance.structSize == sizeof g_instance && g_instance.number == 32767u && g_instance.model == 3u);
        CHECK(g_instance.flags == WXL_GX_MODEL_INSTANCE_ATTACHED && g_instance.textureBytes == sizeof(WXL_GxModelTexture));
        CHECK(!g_instance.sections && !g_instance.textures && !g_instance.sectionCount && !g_instance.textureCount && g_instance.matrix[15] == 0.0f);

        float matrix[16];
        for (int i = 0; i < 16; ++i)
            matrix[i] = static_cast<float>(i);
        models.InstanceMade(GxModel::Still(5u, 3u, matrix));
        CHECK(g_instance.number == 5u && g_instance.model == 3u && g_instance.flags == WXL_GX_MODEL_INSTANCE_STILL);
        CHECK(g_instance.matrix[0] == 0.0f && g_instance.matrix[12] == 12.0f && g_instance.matrix[15] == 15.0f);
        CHECK(models.ModelGone(1u) == WXL_GX_MODEL_OK && models.InstanceGone(2u) == WXL_GX_MODEL_OK && g_gone[0] == 1u && g_gone[1] == 2u);
        CHECK(models.Clear() == WXL_GX_MODEL_OK && g_clears == 1u);

        uint32_t drawn = 0;
        CHECK(models.Frame(GxModel::MakeFrame(), drawn) == WXL_GX_MODEL_NO_LIGHT && drawn == 5u);
        CHECK(g_frame.structSize == sizeof g_frame && g_frame.lightBytes == sizeof(WXL_GxBuildingLight) && g_frame.fogBytes == sizeof(WXL_GxGroundFog));
        CHECK(g_frame.roomBytes == sizeof(WXL_GxModelLight) && g_frame.visibleBytes == sizeof(WXL_GxModelVisible) && g_frame.valueBytes == sizeof(WXL_GxModelValue));
        CHECK(!g_frame.light && !g_frame.lateFogs && !g_frame.rooms && !g_frame.visible && !g_frame.values && !g_frame.visibleCount && !g_frame.valueCount);

        CHECK(!g_frame.flags && models.Here() == WXL_GX_MODEL_LATER);

        const WXL_GxModelVisible visible = GxModel::Visible(9u, 2u);
        CHECK(visible.instance == 9u && visible.level == 2u && visible.opacity == 1.0f && visible.light == WXL_GX_MODEL_LIGHT_OF_FRAME);
        CHECK(!visible.flags && !visible.boneCount && !visible.bones);
    }

    void Bones()
    {
        // The client gives a place p as p * matrix, by rows with the move last; a bone gives the same place, row by row.
        const float matrix[16] = { 0.0f, 2.0f, 0.0f, 0.0f, -2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 10.0f, 20.0f, 30.0f, 1.0f };
        const float p[4]       = { 1.0f, 2.0f, 3.0f, 1.0f };
        const WXL_GxModelBone bone = GxModel::Bone(matrix);
        for (int i = 0; i < 3; ++i)
        {
            float client = 0.0f, ours = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                client += p[k] * matrix[4 * k + i];
                ours += bone.rows[4 * i + k] * p[k];
            }
            CHECK(client == ours);
        }
        CHECK(bone.rows[3] == 10.0f && bone.rows[7] == 20.0f && bone.rows[11] == 30.0f && bone.rows[4] == 2.0f && bone.rows[1] == -2.0f);
    }

    void ReadyBits()
    {
        const GxModel models(&g_table);
        GxModel::Bits bits;
        std::memset(&bits, 0xFF, sizeof bits);
        models.Ready(bits);   // what the renderer does not give reads 0
        CHECK(GxModel::IsReady(bits, 0u) && GxModel::IsReady(bits, 31u) && GxModel::IsReady(bits, 32u) && GxModel::IsReady(bits, 63u));
        CHECK(!GxModel::IsReady(bits, 1u) && !GxModel::IsReady(bits, 64u) && !GxModel::IsReady(bits, WXL_GX_MODEL_MAX_MODELS - 1u));
        CHECK(!GxModel::IsReady(bits, WXL_GX_MODEL_MAX_MODELS));
        g_words = 0u;
        models.Ready(bits);
        CHECK(!GxModel::IsReady(bits, 0u));
    }
}

int main()
{
    Wrapper();
    Bones();
    ReadyBits();
    std::printf("%s\n", g_failures ? "gx-model-check: failures" : "gx-model-check: ok");
    return g_failures ? 1 : 0;
}
