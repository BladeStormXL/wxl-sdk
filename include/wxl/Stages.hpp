// SPDX-License-Identifier: GPL-3.0-or-later
// Stages: the wxl.stages service in C++, several models in one frame, seen by one camera.
//
//     Service<Stages> stages;
//     if (!stages) return; // a client without it
//     stages->OnTold([](StageModel model, const StageNotice& notice) { ... }); // ready, never, the end of an animation
//     auto shop = stages->Open(frame);                                         // of the type Model
//     shop->SetCamera(StageCamera::From(5, 0, 1.5f).To(0, 0, 1).FieldOfView(0.9f));
//     auto body = shop->Add(ModelToAdd(display));
//     auto sword = shop->Add(ModelToAdd("Item\\ObjectComponents\\Weapon\\Sword.m2"));
//     sword->Place(StagePlace::On(*body, 1));      // in the right hand
//     body->Animate(StageAnimation(0).HoldAt(0));  // a pose
//
// The screen where a character is made, with the character the client has there:
//
//     auto screen = stages->Open(creationFrame);                       // while it is shown, and again each time it is
//     auto character = screen->ClientModel(StageBody::Character);
//     character->Wear(StageClothes().Item(WXL_OUTFIT_CHEST, display)); // ready again for each new body: animate it from OnTold
//     auto background = screen->ClientModel(StageBody::Background);
//     if (stages->CanBlur()) screen->Blur(0.01f, *background);         // the character stays sharp

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Script.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Stages.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

namespace wxl
{
    class StageModel;

    /// The camera of a stage, or one of a file. As made here: level, 0.9 radians across the diagonal, from 0.1 to 100 yards.
    struct StageCamera : WXL_StageCamera
    {
        StageCamera() : WXL_StageCamera{ sizeof(WXL_StageCamera), 0, 0, 0, 0, 0, 0, 0, 0.9f, 0.1f, 100 } {}

        static StageCamera From(float atX, float atY, float atZ)
        {
            StageCamera camera;
            camera.x = atX, camera.y = atY, camera.z = atZ;
            return camera;
        }
        StageCamera& To(float atX, float atY, float atZ) { return targetX = atX, targetY = atY, targetZ = atZ, *this; }
        StageCamera& Roll(float radians) { return roll = radians, *this; }
        StageCamera& FieldOfView(float radians) { return fieldOfView = radians, *this; }
        StageCamera& Clip(float nearest, float farthest) { return nearClip = nearest, farClip = farthest, *this; }
    };

    /// What to put on a stage: a display, with an outfit or not, a file by its path, which may be digits (wxl/abi/Files.h),
    /// or by ModelToAdd::File its data number, which Add refuses when no file has it. The path and the outfit are read by Add: they live
    /// until then.
    struct ModelToAdd : WXL_StageAdd
    {
        explicit ModelToAdd(uint32_t ofDisplay) : WXL_StageAdd{ sizeof(WXL_StageAdd), 0, nullptr, nullptr, ofDisplay, 0 } {}
        /// The display of the outfit, dressed so.
        explicit ModelToAdd(const ModelOutfit& worn) : WXL_StageAdd{ sizeof(WXL_StageAdd), 0, nullptr, &worn, worn.display, 0 } {}
        explicit ModelToAdd(const char* path) : WXL_StageAdd{ sizeof(WXL_StageAdd), 0, path, nullptr, 0, 0 } {}

        static ModelToAdd File(uint32_t number)
        {
            ModelToAdd what(0u);
            what.fileId = number;
            return what;
        }
    };

    /// Where a model stands: on the stage, or on a point of another model of it. As made here: of its own size, shown.
    struct StagePlace : WXL_StagePlace
    {
        explicit StagePlace(float atX = 0, float atY = 0, float atZ = 0)
            : WXL_StagePlace{ sizeof(WXL_StagePlace), 0, 0, 0, atX, atY, atZ, 0, 0, 0, 1, 1, 0 }
        {
        }
        static StagePlace On(const StageModel& parent, uint32_t attachment);

        StagePlace& At(float atX, float atY, float atZ) { return x = atX, y = atY, z = atZ, *this; }
        /// In radians: to its left, its front down, its left side up.
        StagePlace& Turn(float toLeft, float down = 0, float over = 0) { return yaw = toLeft, pitch = down, roll = over, *this; }
        StagePlace& Scale(float by) { return scale = by, *this; }
        StagePlace& Alpha(float to) { return alpha = to, *this; }
        StagePlace& Hide(bool hidden = true) { return flags = hidden ? WXL_STAGE_HIDDEN : 0, *this; }
    };

    /// An animation of AnimationData. As made here: of the whole model, from its start, as the file has it, a variation the client picks.
    struct StageAnimation : WXL_StageAnimation
    {
        explicit StageAnimation(int32_t number) : WXL_StageAnimation{ sizeof(WXL_StageAnimation), number, -1, -1, 0, 1, 0 } {}
        /// The part does again what the body does.
        static StageAnimation GiveBack(int32_t ofKeyBone) { return StageAnimation(-1).Part(ofKeyBone); }

        StageAnimation& Variation(int32_t number) { return variation = number, *this; }
        StageAnimation& Part(int32_t ofKeyBone) { return keyBone = ofKeyBone, *this; }
        StageAnimation& From(uint32_t ms) { return start = ms, *this; }
        StageAnimation& Speed(float factor) { return speed = factor, *this; }
        /// It stays in this pose.
        StageAnimation& HoldAt(uint32_t ms) { return start = ms, speed = 0, *this; }
        StageAnimation& Blend() { return flags |= WXL_STAGE_BLEND, *this; }
        StageAnimation& Once() { return flags |= WXL_STAGE_ONCE, *this; }
    };

    /// What a character wears and holds, by rows of ItemDisplayInfo. As made here: nothing.
    struct StageClothes : WXL_StageClothes
    {
        StageClothes() : WXL_StageClothes{ sizeof(WXL_StageClothes), {}, {} } {}
        /// At WXL_OUTFIT_*; another place is left alone.
        StageClothes& Item(uint32_t place, uint32_t itemDisplay)
        {
            if (place < WXL_OUTFIT_ITEMS) items[place] = itemDisplay;
            return *this;
        }
        /// At WXL_STAGE_MAIN_HAND, _OFF_HAND or _RANGED, with the inventory type of the item; another place is left alone.
        StageClothes& Weapon(uint32_t place, uint32_t itemDisplay, uint32_t inventoryType)
        {
            if (place < WXL_STAGE_WEAPONS) weapons[place] = { itemDisplay, inventoryType };
            return *this;
        }
    };

    /// The two models the client has on the screen where a character is made.
    enum class StageBody : uint32_t
    {
        Background = WXL_STAGE_BACKGROUND,
        Character  = WXL_STAGE_CHARACTER,
    };

    /// What a model is told of.
    struct StageNotice
    {
        uint32_t what    = 0;  ///< WXL_STAGE_*
        int32_t  keyBone = -1; ///< of the animation that ended; -1 for the whole

        bool Ready() const { return what == WXL_STAGE_READY; }
        bool Never() const { return what == WXL_STAGE_NEVER; }
        bool Ended() const { return what == WXL_STAGE_ENDED; }
    };

    namespace detail
    {
        /// The service's table, for a model that is told of.
        inline const WXL_StagesApi* StagesApi()
        {
            return Api() ? static_cast<const WXL_StagesApi*>(Api()->GetInterface(WXL_STAGES_API_NAME, WXL_STAGES_API_VERSION)) : nullptr;
        }
        inline Result<void> StageAnswer(int status)
        {
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }
        /// Whether the table reaches ClientModel and Wear.
        inline bool HasClientModels(const WXL_StagesApi* api)
        {
            return api && api->structSize >= offsetof(WXL_StagesApi, Wear) + sizeof api->Wear;
        }
        /// Whether the table reaches SetBlur.
        inline bool HasBlur(const WXL_StagesApi* api)
        {
            return api && api->structSize >= offsetof(WXL_StagesApi, SetBlur) + sizeof api->SetBlur;
        }
    }

    /// A model on a stage of this extension. A number: copy it, keep it. It stays when this is destroyed; Remove takes it off. What is
    /// asked of one that is gone is Error::Denied, or nothing.
    class StageModel
    {
    public:
        StageModel() = default;
        StageModel(const WXL_StagesApi* api, WXL_StageModel id) : m_api(api), m_id(id) {}

        WXL_StageModel Id() const { return m_id; }
        /// Whether one was ever given here, not whether it is still on the stage.
        explicit operator bool() const { return m_id != 0; }

        Result<void> Place(const WXL_StagePlace& place) const { return Ask([&] { return m_api->Place(m_id, &place); }); }
        Result<void> Animate(const WXL_StageAnimation& what) const { return Ask([&] { return m_api->Animate(m_id, &what); }); }
        /// With all that stands on it. `letEnd`: once its particles are gone, and its places are given back then.
        Result<void> Remove(bool letEnd = false) const
        {
            return Ask([&] { return m_api->Remove(m_id, letEnd ? WXL_STAGE_LET_END : 0); });
        }

        /// A character: these and nothing else, StageClothes() for bare. Error::Unsupported from a client that has it not.
        Result<void> Wear(const WXL_StageClothes& clothes) const { return Dress(&clothes); }
        /// Those of its class, or those its display came with.
        Result<void> WearOwn() const { return Dress(nullptr); }

        // Of one that was told ready.

        /// A camera of its file, where it is now.
        std::optional<StageCamera> Camera(uint32_t index = 0) const
        {
            StageCamera camera;
            return Read([&] { return m_api->Camera(m_id, index, &camera); }) ? std::optional(camera) : std::nullopt;
        }
        /// Where an attachment is now.
        std::optional<WXL_StagePoint> Point(uint32_t attachment) const
        {
            WXL_StagePoint point{};
            point.structSize = sizeof point;
            return Read([&] { return m_api->Point(m_id, attachment, &point); }) ? std::optional(point) : std::nullopt;
        }
        /// The length of an animation in ms, of the model's own only.
        std::optional<uint32_t> Length(uint32_t animation, int32_t variation = -1) const
        {
            uint32_t ms = 0;
            return Read([&] { return m_api->Sequence(m_id, animation, variation, &ms); }) ? std::optional(ms) : std::nullopt;
        }
        bool HasPart(uint32_t keyBone) const
        {
            return Read([&] { return m_api->HasBone(m_id, keyBone); });
        }

        friend bool operator==(const StageModel& a, const StageModel& b) { return a.m_id == b.m_id; }

    private:
        template <class F>
        Result<void> Ask(F&& call) const
        {
            return detail::StageAnswer(m_api && m_id ? call() : WXL_E_DENIED);
        }
        Result<void> Dress(const WXL_StageClothes* clothes) const
        {
            if (m_api && m_id && !detail::HasClientModels(m_api)) return Error::Unsupported;
            return Ask([&] { return m_api->Wear(m_id, clothes); });
        }
        template <class F>
        bool Read(F&& call) const
        {
            return m_api && m_id && call() != 0;
        }

        const WXL_StagesApi* m_api = nullptr;
        WXL_StageModel       m_id  = 0;
    };

    inline StagePlace StagePlace::On(const StageModel& parent, uint32_t attachment)
    {
        StagePlace place;
        place.parent = parent.Id(), place.point = attachment;
        return place;
    }

    /// A stage of this extension. A number: copy it, keep it. It stays open when this is destroyed, until Close, the end of its frame or
    /// of the interface.
    class Stage
    {
    public:
        Stage() = default;
        Stage(const WXL_StagesApi* api, WXL_Stage id) : m_api(api), m_id(id) {}

        WXL_Stage Id() const { return m_id; }
        /// Whether one was ever given here, not whether it is still open.
        explicit operator bool() const { return m_id != 0; }

        /// With all its models.
        Result<void> Close() const { return Ask([&] { return m_api->Close(m_id); }); }
        /// Nothing is drawn before the first one.
        Result<void> SetCamera(const WXL_StageCamera& camera) const { return Ask([&] { return m_api->SetCamera(m_id, &camera); }); }
        /// It may be placed and animated at once, and is drawn once it is ready.
        Result<StageModel> Add(const WXL_StageAdd& what) const
        {
            WXL_StageModel model  = 0;
            const int      status = m_api && m_id ? m_api->Add(m_id, &what, &model) : WXL_E_DENIED;
            if (status != WXL_OK) return static_cast<Error>(status);
            return StageModel(m_api, model);
        }

        /// One of the client's own, on the screen where a character is made: the same model each time, told ready again whenever the client
        /// made it again, its animations gone. Error::Unsupported from a client that has it not.
        Result<StageModel> ClientModel(StageBody which) const
        {
            if (m_api && m_id && !detail::HasClientModels(m_api)) return Error::Unsupported;
            WXL_StageModel model  = 0;
            const int      status = m_api && m_id ? m_api->ClientModel(m_id, static_cast<uint32_t>(which), &model) : WXL_E_DENIED;
            if (status != WXL_OK) return static_cast<Error>(status);
            return StageModel(m_api, model);
        }

        /// Blurs these models of the stage behind all the others, which stay sharp, in place of those of the last call. `strength` in parts
        /// of the height of the frame: 0.01 is clearly blurred. Error::Denied, with nothing changed: one that is no model of this stage, or
        /// is removed. Error::Unsupported: see Stages::CanBlur.
        template <std::same_as<StageModel>... Models>
        Result<void> Blur(float strength, const StageModel& first, const Models&... others) const
        {
            const WXL_StageModel behind[] = { first.Id(), others.Id()... };
            return Blur(strength, behind);
        }
        /// By their numbers, for a list that changes.
        Result<void> Blur(float strength, std::span<const WXL_StageModel> behind) const
        {
            if (m_api && m_id && !detail::HasBlur(m_api)) return Error::Unsupported;
            return Ask([&] { return m_api->SetBlur(m_id, behind.data(), static_cast<uint32_t>(behind.size()), strength); });
        }
        /// All of them sharp again.
        Result<void> Unblur() const { return Blur(0, std::span<const WXL_StageModel>()); }

        friend bool operator==(const Stage& a, const Stage& b) { return a.m_id == b.m_id; }

    private:
        template <class F>
        Result<void> Ask(F&& call) const
        {
            return detail::StageAnswer(m_api && m_id ? call() : WXL_E_DENIED);
        }

        const WXL_StagesApi* m_api = nullptr;
        WXL_Stage            m_id  = 0;
    };

    /// `Service<Stages> stages;`. Absent on a client that has none of it. wxl/abi/Stages.h says what the
    /// extensions share; main thread only.
    class Stages
    {
    public:
        Stages() = default;
        explicit Stages(const WXL_StagesApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_StagesApi* Table() const { return m_api; }

        /// Whether this core and this client have Stage::Blur.
        bool CanBlur() const { return detail::HasBlur(m_api); }

        /// Of a frame of the type Model without a model and without a stage, or of the screen where a character is made while it is shown.
        /// Error::Denied: another frame, one that shows the stage of another extension, or no place for one more.
        Result<Stage> Open(const Widget& frame) const
        {
            if (!m_api) return Error::Unsupported;
            WXL_Stage stage = 0;
            if (const int status = m_api->Open(frame.Id(), &stage); status != WXL_OK) return static_cast<Error>(status);
            return Stage(m_api, stage);
        }

        /// Calls handler(StageModel, const StageNotice&) for the models of this extension, at the start of a frame: compare the model with
        /// those kept. Ask before the first Add. The handler is a lambda without captures.
        template <class F>
        Result<void> OnTold(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "Stages: the handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, StageModel, const StageNotice&>,
                          "Stages: the handler takes a StageModel and a const StageNotice&");
            if (!m_api) return Error::Unsupported;
            return detail::StageAnswer(m_api->OnTold(
                [](void*, WXL_StageModel model, uint32_t what, int32_t keyBone) {
                    detail::Boundary([=] { F{}(StageModel(detail::StagesApi(), model), StageNotice{ what, keyBone }); });
                },
                nullptr));
        }

    private:
        const WXL_StagesApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Stages>
    {
        using Table                           = WXL_StagesApi;
        static constexpr const char* kName    = WXL_STAGES_API_NAME;
        static constexpr uint32_t    kVersion = WXL_STAGES_API_VERSION;
    };
}
