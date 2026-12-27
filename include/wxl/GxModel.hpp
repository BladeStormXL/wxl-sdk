// SPDX-License-Identifier: GPL-3.0-or-later
// GxModel: the wxl.gxmodel service in C++.
//
//     static const Service<GxModel> service;
//     const GxModel* models = service.Get();
//     if (models && models->Available())
//     {
//         if (models->Session() != known) { /* tell everything again */ }
//         while (models->Room())  /* the nearest first */
//         {
//             /* ModelMade before its first instance, then InstanceMade; stop at LATER */
//         }
//         models->Ready(ready);
//         WXL_GxModelFrame frame = GxModel::MakeFrame();
//         /* visible: the instances of models with GxModel::IsReady(ready, model) first, from the nearest on; drawCount; rooms; values */
//         uint32_t drawn  = 0;
//         uint32_t answer = models->Frame(frame, drawn);       // with the light the ground told
//         if (answer == WXL_GX_MODEL_NO_LIGHT)
//         {
//             WXL_GxBuildingLight light = GxBuilding::Light(); /* its values */
//             frame.light = &light;
//             answer = models->Frame(frame, drawn);
//         }
//         /* the first `drawn` are left out of the client's draws, 0 when the answer is not OK; the client draws the others */
//     }
//
// With frame.flags = WXL_GX_MODEL_FRAME_EARLY, Frame is called before the ground is drawn, and Here at the first pass of models.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/GxModel.h"

#include <cstdint>
#include <cstring>

namespace wxl
{
    /// The models of the world drawn by the renderer from files and instances it is told once, which a renderer that draws the
    /// GX stream itself publishes.
    class GxModel
    {
    public:
        /// The bits of every model, as Ready fills them.
        struct Bits
        {
            uint32_t words[WXL_GX_MODEL_READY_WORDS] = {};
        };

        GxModel() = default;
        explicit GxModel(const WXL_GxModelApi* api) : m_api(api) {}

        /// The C table.
        const WXL_GxModelApi* Table() const { return m_api; }

        /// True while the renderer draws the models in this session.
        bool Available() const { return m_api->Available() != 0; }

        /// The renderer's session: with another one than before, everything is told again.
        uint32_t Session() const { return m_api->Session(); }

        /// The bytes of models and instances this frame still takes, after what the ground and the buildings told in it.
        uint32_t Room() const { return m_api->Room(); }

        /// WXL_GX_MODEL_OK, or why nothing was taken (LastError() says more of an INVALID).
        uint32_t    Clear() const { return m_api->Clear(); }
        uint32_t    ModelMade(const WXL_GxModel& model) const { return m_api->ModelMade(&model); }
        uint32_t    ModelGone(uint32_t number) const { return m_api->ModelGone(number); }
        uint32_t    InstanceMade(const WXL_GxModelInstance& instance) const { return m_api->InstanceMade(&instance); }
        uint32_t    InstanceGone(uint32_t number) const { return m_api->InstanceGone(number); }
        uint32_t    Frame(const WXL_GxModelFrame& frame, uint32_t& drawn) const { return m_api->Frame(&frame, &drawn); }
        /// The colours of the list last taken with WXL_GX_MODEL_FRAME_EARLY.
        uint32_t    Here() const { return m_api->Here(); }
        const char* LastError() const { return m_api->LastError(); }

        /// Every bit, those the renderer does not give 0.
        void Ready(Bits& bits) const
        {
            const uint32_t written = m_api->Ready(bits.words, WXL_GX_MODEL_READY_WORDS);
            for (uint32_t i = written; i < WXL_GX_MODEL_READY_WORDS; ++i)
                bits.words[i] = 0u;
        }

        static bool IsReady(const Bits& bits, uint32_t model)
        {
            return model < WXL_GX_MODEL_MAX_MODELS && (bits.words[model / 32u] >> (model % 32u) & 1u) != 0u;
        }

        /// A model whose skins, textures and counts are to be given.
        static WXL_GxModel Model(uint32_t number, const char* path)
        {
            WXL_GxModel model;
            std::memset(&model, 0, sizeof model);
            model.structSize = sizeof model;
            model.number     = number;
            model.path       = path;
            return model;
        }

        /// An instance that moves, all its sections shown, without a texture of its own.
        static WXL_GxModelInstance Instance(uint32_t number, uint32_t model, uint32_t flags = 0)
        {
            WXL_GxModelInstance instance;
            std::memset(&instance, 0, sizeof instance);
            instance.structSize   = sizeof instance;
            instance.number       = number;
            instance.model        = model;
            instance.flags        = flags;
            instance.textureBytes = sizeof(WXL_GxModelTexture);
            return instance;
        }

        /// One that never moves, its place @p matrix (16 numbers, by rows as the client keeps it).
        static WXL_GxModelInstance Still(uint32_t number, uint32_t model, const float* matrix)
        {
            WXL_GxModelInstance instance = Instance(number, model, WXL_GX_MODEL_INSTANCE_STILL);
            std::memcpy(instance.matrix, matrix, sizeof instance.matrix);
            return instance;
        }

        /// A bone from a matrix of 16 numbers as the client keeps it, whose rows 0 to 2 are the axes and row 3 the move.
        static WXL_GxModelBone Bone(const float* matrix)
        {
            WXL_GxModelBone bone;
            for (int i = 0; i < 3; ++i)
                for (int k = 0; k < 4; ++k)
                    bone.rows[4 * i + k] = matrix[4 * k + i];
            return bone;
        }

        /// An entry at the base level, whole and opaque, in the light of the frame, its bones to be given.
        static WXL_GxModelVisible Visible(uint32_t instance, uint32_t level = 0)
        {
            WXL_GxModelVisible visible;
            std::memset(&visible, 0, sizeof visible);
            visible.instance = instance;
            visible.level    = level;
            visible.opacity  = 1.0f;
            visible.light    = WXL_GX_MODEL_LIGHT_OF_FRAME;
            return visible;
        }

        /// A frame without an instance, its light the one last told in it.
        static WXL_GxModelFrame MakeFrame()
        {
            WXL_GxModelFrame frame;
            std::memset(&frame, 0, sizeof frame);
            frame.structSize   = sizeof frame;
            frame.lightBytes   = sizeof(WXL_GxBuildingLight);
            frame.fogBytes     = sizeof(WXL_GxGroundFog);
            frame.roomBytes    = sizeof(WXL_GxModelLight);
            frame.visibleBytes = sizeof(WXL_GxModelVisible);
            frame.valueBytes   = sizeof(WXL_GxModelValue);
            return frame;
        }

    private:
        const WXL_GxModelApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::GxModel>
{
    using Table                           = WXL_GxModelApi;
    static constexpr const char* kName    = WXL_GX_MODEL_API_NAME;
    static constexpr uint32_t    kVersion = WXL_GX_MODEL_API_VERSION;
};
