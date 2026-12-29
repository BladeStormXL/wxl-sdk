// SPDX-License-Identifier: GPL-3.0-or-later
// HeldSounds: the wxl.held-sounds service in C++, sounds an extension starts and holds until they end or it stops them.
//
//     Service<HeldSounds> sounds;
//     if (!sounds) return; // a client without it
//     auto wind = sounds->Play(SoundToPlay("Sound\\Ambience\\Wind.ogg").Loop().On(WXL_SOUND_CHANNEL_AMBIENCE).FadeIn(1));
//     if (wind) m_wind = *wind;
//     ...
//     m_wind.Stop(1); // fades out in a second

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/HeldSounds.h"

#include <cstdint>
#include <type_traits>

namespace wxl
{
    /// What to play: a path, which may be digits (wxl/abi/Files.h), or the data number of a file. As made here: once, at full volume, among
    /// the effects. The path is read by Play: it lives until then.
    struct SoundToPlay : WXL_SoundPlay
    {
        explicit SoundToPlay(const char* path) : WXL_SoundPlay{ sizeof(WXL_SoundPlay), 0, path, WXL_SOUND_CHANNEL_EFFECTS, 0, 1, 0 } {}
        explicit SoundToPlay(uint32_t number) : WXL_SoundPlay{ sizeof(WXL_SoundPlay), number, nullptr, WXL_SOUND_CHANNEL_EFFECTS, 0, 1, 0 }
        {
        }

        SoundToPlay& On(uint32_t ofChannel) { return channel = ofChannel, *this; }
        SoundToPlay& Loop() { return flags |= WXL_SOUND_PLAY_LOOP, *this; }
        SoundToPlay& Volume(float part) { return volume = part, *this; }
        SoundToPlay& FadeIn(float seconds) { return fadeIn = seconds, *this; }
    };

    namespace detail
    {
        /// The service's table, for a sound that is over.
        inline const WXL_HeldSoundsApi* HeldSoundsApi()
        {
            return Api() ? static_cast<const WXL_HeldSoundsApi*>(Api()->GetInterface(WXL_HELD_SOUNDS_API_NAME, WXL_HELD_SOUNDS_API_VERSION))
                         : nullptr;
        }
    }

    /// A sound this extension started. A number: copy it, keep it. It goes on when this is destroyed; Stop ends it.
    class HeldSound
    {
    public:
        HeldSound() = default;
        HeldSound(const WXL_HeldSoundsApi* api, WXL_HeldSound id) : m_api(api), m_id(id) {}

        WXL_HeldSound Id() const { return m_id; }
        /// From Play to the end, silent or not; false once it fades out.
        bool     Playing() const { return m_api && m_id && m_api->Playing(m_id) != 0; }
        explicit operator bool() const { return Playing(); }

        /// At once, or in so many seconds. Error::Denied for one that is over.
        Result<void> Stop(float fade = 0) const { return Ask([&] { return m_api->Stop(m_id, fade); }); }
        /// 0 to 1, a part of what the player chose.
        Result<void> SetVolume(float volume) const { return Ask([&] { return m_api->SetVolume(m_id, volume); }); }

        friend bool operator==(const HeldSound& a, const HeldSound& b) { return a.m_id == b.m_id; }

    private:
        template <class F>
        Result<void> Ask(F&& call) const
        {
            const int status = m_api && m_id ? call() : WXL_E_DENIED;
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }

        const WXL_HeldSoundsApi* m_api = nullptr;
        WXL_HeldSound            m_id  = 0;
    };

    /// `Service<HeldSounds> sounds;`. Absent on a client that has none of it.
    /// wxl/abi/HeldSounds.h says what the extensions share; main thread only.
    class HeldSounds
    {
    public:
        HeldSounds() = default;
        explicit HeldSounds(const WXL_HeldSoundsApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_HeldSoundsApi* Table() const { return m_api; }

        /// Error::Denied for a file there is not, no free place, a channel that is off for what plays once, a film.
        Result<HeldSound> Play(const SoundToPlay& what) const
        {
            if (!m_api) return Error::Unsupported;
            WXL_HeldSound sound = 0;
            if (const int status = m_api->Play(&what, &sound); status != WXL_OK) return static_cast<Error>(status);
            return HeldSound(m_api, sound);
        }

        /// Calls handler(HeldSound) for each sound of this extension that is over, at the start of a frame, whatever ended it: compare it
        /// with the one kept. The next one may be played there. The handler is a lambda without captures.
        template <class F>
        Result<void> OnEnded(F) const
        {
            static_assert(std::is_empty_v<F> && std::is_default_constructible_v<F>,
                          "HeldSounds: the handler captures nothing (the core keeps a plain function)");
            static_assert(std::is_invocable_v<F, HeldSound>, "HeldSounds: the handler takes a HeldSound");
            if (!m_api) return Error::Unsupported;
            const int status = m_api->OnEnded(
                [](void*, WXL_HeldSound sound) {
                    detail::Boundary([sound] { F{}(HeldSound(detail::HeldSoundsApi(), sound)); });
                },
                nullptr);
            return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status));
        }

    private:
        const WXL_HeldSoundsApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<HeldSounds>
    {
        using Table                           = WXL_HeldSoundsApi;
        static constexpr const char* kName    = WXL_HELD_SOUNDS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_HELD_SOUNDS_API_VERSION;
    };
}
