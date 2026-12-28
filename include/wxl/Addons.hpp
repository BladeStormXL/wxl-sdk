// SPDX-License-Identifier: GPL-3.0-or-later
// Addons: the wxl.addons service in C++, addons of the interface that an extension loads and answers for.
//
//     class Mine : public AddonSource
//     {
//         uint32_t State(const char* name) override { return IsThere(name) ? WXL_ADDON_LOADED : WXL_ADDON_NOT_LOADED; }
//         bool     Load(const char* name) override { return ui->LoadFiles(FilesOf(name), name) && Loaded(name); }
//     } mine;
//     Service<Addons> addons;
//     if (addons) (void)addons->Add("MyAddon", mine); // in OnStart: before the client makes its list, at the login

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Result.hpp"
#include "wxl/Service.hpp"
#include "wxl/abi/Addons.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace wxl
{
    /// Whether an addon can be loaded: `return {};` for yes, `return { WXL_ADDON_DISABLED };` for no, and
    /// `return { WXL_ADDON_NO_REASON, WXL_ADDON_MISSING };` when it is one of those it needs.
    struct AddonLoadable
    {
        uint32_t reason           = WXL_ADDON_NO_REASON;
        uint32_t dependencyReason = WXL_ADDON_NO_REASON;

        explicit operator bool() const { return !reason && !dependencyReason; }
    };

    /// What an extension answers about its addons: wxl/abi/Addons.h says when each is asked. `name` is as it was added. One object may
    /// answer for any number of them, and lives until the extension ends or has removed them all.
    class AddonSource
    {
    public:
        AddonSource()                              = default;
        AddonSource(const AddonSource&)            = delete;
        AddonSource& operator=(const AddonSource&) = delete;

        /// WXL_ADDON_UNKNOWN to WXL_ADDON_LOADED, of the interface of the game.
        virtual uint32_t State(const char* name) = 0;
        /// `demand`: a script or another addon asks; else it would be loaded with the interface.
        virtual AddonLoadable Loadable(const char* /*name*/, bool /*demand*/) { return {}; }
        /// Loads it, with those it needs, and signals ADDON_LOADED. Interface::LoadFiles is taken directly in here, whoever asks.
        virtual bool Load(const char* name) = 0;
        /// A line of its table of contents: "Title", "Notes", "X-...", in any case.
        virtual std::optional<std::string> Metadata(const char* /*name*/, const char* /*key*/) { return std::nullopt; }

    protected:
        ~AddonSource() = default;

    private:
        friend class Addons;
        std::string m_text; ///< the last line answered, until the next
    };

    /// `Service<Addons> addons;`. Absent on a 32-bit client, and on a 64-bit one that has none of it. Main thread only.
    class Addons
    {
    public:
        Addons() = default;
        explicit Addons(const WXL_AddonsApi* api) : m_api(api) {}

        explicit operator bool() const { return m_api != nullptr; }

        /// The C table.
        const WXL_AddonsApi* Table() const { return m_api; }

        /// `source` answers for this name from now on. Error::Denied when another extension has it: the log says which.
        Result<void> Add(const char* name, AddonSource& source) const
        {
            if (!m_api) return Error::Unsupported;
            static constexpr WXL_AddonAnswers kAnswers = { sizeof(WXL_AddonAnswers), 0, &State, &Loadable, &Load, &Metadata };
            return Answer(m_api->Add(name, &kAnswers, &source));
        }

        /// The name is unknown from now on; what was loaded stays loaded. Error::NotFound for one this extension has not.
        Result<void> Remove(const char* name) const { return m_api ? Answer(m_api->Remove(name)) : Error::Unsupported; }

    private:
        static Result<void> Answer(int status) { return status == WXL_OK ? Result<void>() : Result<void>(static_cast<Error>(status)); }

        static uint32_t __cdecl State(void* user, const char* name)
        {
            uint32_t state = WXL_ADDON_UNKNOWN;
            detail::Boundary([&] { state = static_cast<AddonSource*>(user)->State(name); });
            return state;
        }
        static int __cdecl Loadable(void* user, const char* name, int demand, uint32_t* reason, uint32_t* dependencyReason)
        {
            AddonLoadable answer{ WXL_ADDON_MISSING };
            detail::Boundary([&] { answer = static_cast<AddonSource*>(user)->Loadable(name, demand != 0); });
            *reason           = answer.reason;
            *dependencyReason = answer.dependencyReason;
            return answer ? 1 : 0;
        }
        static int __cdecl Load(void* user, const char* name)
        {
            int loaded = 0;
            detail::Boundary([&] { loaded = static_cast<AddonSource*>(user)->Load(name) ? 1 : 0; });
            return loaded;
        }
        static const char* __cdecl Metadata(void* user, const char* name, const char* key)
        {
            const char* text = nullptr;
            detail::Boundary([&] {
                auto* const source = static_cast<AddonSource*>(user);
                if (std::optional<std::string> line = source->Metadata(name, key))
                    source->m_text = std::move(*line), text = source->m_text.c_str();
            });
            return text;
        }

        const WXL_AddonsApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Addons>
    {
        using Table                           = WXL_AddonsApi;
        static constexpr const char* kName    = WXL_ADDONS_API_NAME;
        static constexpr uint32_t    kVersion = WXL_ADDONS_API_VERSION;
    };
}
